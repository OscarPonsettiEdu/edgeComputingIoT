#include "usb_source.h"

#include <Arduino.h>
#include <cstring>

#include "raw_log.h"
#include "shared.h"

namespace {

constexpr char kMagic[] = "ICESUSB\n";
constexpr char kNew[] = "ICESNEW\n";
constexpr char kGet[] = "ICESGET\n";
constexpr char kTap[] = "ICESTAP\n";
constexpr int kMaxChunk = 250;

enum class Phase { Magic, Op, Count, Body };

Phase gPhase = Phase::Magic;
int gMagic = 0;
uint16_t gCount = 0;
int gGot = 0;
uint8_t gRaw[kMaxChunk * 12];
bool gTaps = false;
float gAx = 0;
float gAy = 0;
float gAz = 0;
float gGx = 0;
float gGy = 0;
float gGz = 0;
bool gHave = false;
volatile uint32_t gRxAt = 0;
int gNew = 0;
int gGet = 0;
int gTapCmd = 0;
// ICESTAP: the samples only feed the tap detector until the three taps.
volatile bool gWait = false;
bool gTapEnd = false;
int gCut = -1;

icesense::Sample decode(const uint8_t* raw) {
  auto i16 = [](const uint8_t* bytes) {
    return static_cast<int16_t>(bytes[0] | (static_cast<uint16_t>(bytes[1]) << 8));
  };
  const int16_t ax = i16(raw);
  const int16_t ay = i16(raw + 2);
  const int16_t az = i16(raw + 4);
  const int16_t gx = i16(raw + 6);
  const int16_t gy = i16(raw + 8);
  const int16_t gz = i16(raw + 10);
  icesense::Sample sample;
  sample.ax = ax / 2048.f;
  sample.ay = ay / 2048.f;
  sample.az = az / 2048.f;
  sample.gx = gx / 16.384f;
  sample.gy = gy / 16.384f;
  sample.gz = gz / 16.384f;
  sample.gyroSat = gx >= 32767 || gx <= -32767 || gy >= 32767 || gy <= -32767 || gz >= 32767 ||
                   gz <= -32767;
  return sample;
}

void consume(icesense::Engine& engine, icesense::TapDetector& taps) {
  for (int i = 0; i < gCount; ++i) {
    const icesense::Sample sample = decode(gRaw + i * 12);
    gAx = sample.ax;
    gAy = sample.ay;
    gAz = sample.az;
    gGx = sample.gx;
    gGy = sample.gy;
    gGz = sample.gz;
    gHave = true;
    icesense::TapSample tap{sample.ax, sample.ay, sample.az, sample.gx, sample.gy, sample.gz};
    if (gWait) {
      // Same rule as the sensor build: nothing reaches the metrics before the
      // third tap, and the training starts half a second after it.
      if (taps.feed(tap)) {
        taps.reset();
        gWait = false;
      }
      continue;
    }
    if (!gTaps) {
      engine.feed(sample);
      // The raw log keeps the bytes as they came: a replay of it is this stream.
      RawSample raw;
      std::memcpy(&raw, gRaw + i * 12, sizeof(raw));
      rawWrite(raw);
      if (gTapEnd && taps.feed(tap)) {
        gTaps = true;
        gCut = engine.sampleCount() - 1 - taps.sinceFirst() - icesense::TapDetector::kCutMargin;
      }
    }
  }
}

}  // namespace

void usbReset(bool waitTaps) {
  gWait = waitTaps;
  // A training started by the taps ends with three more, like the sensor
  // build. ICESNEW replays logs from the first sample and ends only on 'E'.
  gTapEnd = waitTaps || !kLive;
  gCut = -1;
  gPhase = Phase::Magic;
  gMagic = 0;
  gCount = 0;
  gGot = 0;
  gTaps = false;
  gHave = false;
  gRxAt = 0;
}

bool usbWaiting() { return gWait; }

int usbTapCut() { return gTaps ? gCut : -1; }

bool usbReceiving(uint32_t nowMs) {
  const uint32_t at = gRxAt;
  return at != 0 && nowMs - at < 600;
}

bool usbPreview(float& ax, float& ay, float& az, float& gx, float& gy, float& gz) {
  if (!gHave) {
    return false;
  }
  ax = gAx;
  ay = gAy;
  az = gAz;
  gx = gGx;
  gy = gGy;
  gz = gGz;
  return true;
}

bool usbPoll(icesense::Engine& engine, icesense::TapDetector& taps) {
  int budget = 2000;
  while (Serial.available() > 0 && budget-- > 0) {
    const int byte = Serial.read();
    if (byte < 0) {
      break;
    }
    const auto ch = static_cast<uint8_t>(byte);
    if (gPhase == Phase::Magic) {
      if (ch == static_cast<uint8_t>(kMagic[gMagic])) {
        ++gMagic;
        if (kMagic[gMagic] == '\0') {
          gPhase = Phase::Op;
        }
      } else {
        gMagic = ch == static_cast<uint8_t>(kMagic[0]) ? 1 : 0;
      }
      continue;
    }
    if (gPhase == Phase::Op) {
      if (ch == 'E') {
        return true;
      }
      if (ch == 'S') {
        gPhase = Phase::Count;
        gGot = 0;
        gCount = 0;
      }
      continue;
    }
    if (gPhase == Phase::Count) {
      if (gGot == 0) {
        gCount = ch;
        gGot = 1;
        continue;
      }
      gCount = static_cast<uint16_t>(gCount | (static_cast<uint16_t>(ch) << 8));
      gGot = 0;
      if (gCount == 0 || gCount > kMaxChunk) {
        gPhase = Phase::Op;
        continue;
      }
      gPhase = Phase::Body;
      continue;
    }
    gRaw[gGot++] = ch;
    gRxAt = millis();
    if (gGot >= gCount * 12) {
      consume(engine, taps);
      gPhase = Phase::Op;
      gGot = 0;
      if (gTaps) {
        return true;
      }
    }
  }
  return false;
}

namespace {

bool match(uint8_t ch, const char* word, int& at) {
  if (ch == static_cast<uint8_t>(word[at])) {
    ++at;
    if (word[at] == '\0') {
      at = 0;
      return true;
    }
  } else {
    at = ch == static_cast<uint8_t>(word[0]) ? 1 : 0;
  }
  return false;
}

}  // namespace

UsbCmd usbCommand() {
  int budget = 256;
  while (Serial.available() > 0 && budget-- > 0) {
    const int byte = Serial.read();
    if (byte < 0) {
      break;
    }
    const auto ch = static_cast<uint8_t>(byte);
    if (match(ch, kNew, gNew)) {
      return UsbCmd::New;
    }
    if (match(ch, kGet, gGet)) {
      return UsbCmd::Get;
    }
    if (match(ch, kTap, gTapCmd)) {
      return UsbCmd::NewTaps;
    }
  }
  return UsbCmd::None;
}

void usbAckTraining() { Serial.print("TRAINING\n"); }
