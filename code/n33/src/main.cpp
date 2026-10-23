#include <Arduino.h>
#include <string.h>

#include "lsm6ds3.h"
#include "usb_link.h"

namespace {

constexpr size_t kRingSamples = 1000;
constexpr uint16_t kChunkSamples = 20;

Lsm6ds3 gImu;
UsbLink gLink;

int16_t gRing[kRingSamples][6];
size_t gRingHead = 0;
size_t gRingCount = 0;

bool gLogging = false;
uint16_t gOdrHz = 416;
uint32_t gSamples = 0;
uint32_t gOverflow = 0;
uint32_t gUsbDrops = 0;
uint32_t gBytesSent = 0;
uint32_t gHoleIndex[4] = {0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu};
uint32_t gLastDrainMs = 0;
uint32_t gLastStatusMs = 0;
uint32_t gLastPreviewMs = 0;
uint32_t gT0 = 0;
bool gGapNoted = false;
bool gHeaderPending = false;
IcesHeader gHeader = {};

void holdNinaInReset() {
#if defined(NINA_RESETN)
  pinMode(NINA_RESETN, OUTPUT);
  digitalWrite(NINA_RESETN, LOW);
#else
  PORT->Group[0].DIRSET.reg = (1u << 8);
  PORT->Group[0].OUTCLR.reg = (1u << 8);
#endif
}

void noteGap() {
  if (gOverflow < 4) {
    gHoleIndex[gOverflow] = gSamples;
  }
  if (gOverflow < 0xFFFFFFFFu) {
    gOverflow += 1;
  }
}

void onSample(const int16_t sample[6], void* /*context*/) {
  if (!gLogging) {
    return;
  }
  if (gRingCount >= kRingSamples) {
    if (!gGapNoted) {
      noteGap();
      gGapNoted = true;
    }
    return;
  }
  gGapNoted = false;
  const size_t tail = (gRingHead + gRingCount) % kRingSamples;
  memcpy(gRing[tail], sample, sizeof(gRing[tail]));
  gRingCount += 1;
}

void fillHeader(IcesHeader* header) {
  memset(header, 0, sizeof(*header));
  memcpy(header->magic, "ICESLOG1", 8);
  header->header_bytes = 64;
  header->sample_bytes = 12;
  header->odr_hz = gOdrHz;
  header->gyro_fs_dps = 2000;
  header->accel_fs_g = 16;
  header->gyro_bw_hz = gImu.gyroBandwidthHz();
  header->accel_bw_hz = gImu.accelBandwidthHz();
  header->whoami = gImu.whoAmI();
  header->clean_stop = 0;
  header->t0_ms = gT0;
  header->sample_count = gSamples;
  header->overflow_count = gOverflow;
  for (int i = 0; i < 4; ++i) {
    header->hole_index[i] = gHoleIndex[i];
  }
}

bool sendChunk(bool force) {
  if (!gLogging || gRingCount == 0) {
    return true;
  }
  if (gHeaderPending) {
    gHeaderPending = !gLink.sendHeader(gHeader);
    if (gHeaderPending) {
      return false;
    }
  }
  if (!force && gRingCount < kChunkSamples) {
    return true;
  }
  const uint16_t count = gRingCount >= kChunkSamples ? kChunkSamples : static_cast<uint16_t>(gRingCount);
  int16_t packed[kChunkSamples][6];
  for (uint16_t i = 0; i < count; ++i) {
    memcpy(packed[i], gRing[gRingHead], sizeof(packed[i]));
    gRingHead = (gRingHead + 1) % kRingSamples;
  }
  const uint32_t index = gSamples;
  const UsbLink::SendResult sent = gLink.sendSamples(index, &packed[0][0], count);
  if (sent == UsbLink::SendResult::busy) {
    for (uint16_t i = count; i > 0; --i) {
      gRingHead = (gRingHead + kRingSamples - 1) % kRingSamples;
      memcpy(gRing[gRingHead], packed[i - 1], sizeof(gRing[gRingHead]));
    }
    return false;
  }
  if (sent == UsbLink::SendResult::torn) {
    noteGap();
    gUsbDrops += count;
    gRingCount -= count;
    return false;
  }
  gRingCount -= count;
  gSamples += count;
  gBytesSent += static_cast<uint32_t>(count) * 12;
  return true;
}

void sendLiveStatus() {
  UsbStatus status = {};
  status.sensorOk = gImu.ok() ? 1 : 0;
  status.whoami = gImu.whoAmI();
  status.logging = gLogging ? 1 : 0;
  status.ready = (!gLogging && gSamples > 0) ? 1 : 0;
  status.odrHz = gOdrHz;
  status.samples = gSamples;
  status.overflow = gOverflow;
  status.bytesSent = gBytesSent;
  gLink.sendStatus(status);
}

void stopSession(bool clean) {
  if (!gLogging) {
    return;
  }
  gLogging = false;
  bool overflow = false;
  gImu.drain(onSample, nullptr, &overflow);
  if (overflow) {
    noteGap();
  }
  while (gRingCount > 0 && sendChunk(true)) {
  }
  if (gRingCount > 0) {
    noteGap();
    gUsbDrops += static_cast<uint32_t>(gRingCount);
    gRingCount = 0;
    gRingHead = 0;
  }
  gImu.stopFifo();
  gImu.configure(gOdrHz);
  UsbTrailer trailer = {};
  trailer.samples = gSamples;
  trailer.overflow = gOverflow;
  trailer.usbDrops = gUsbDrops;
  for (int i = 0; i < 4; ++i) {
    trailer.holeIndex[i] = gHoleIndex[i];
  }
  trailer.cleanStop = clean ? 1 : 0;
  gLink.sendTrailer(trailer);
  sendLiveStatus();
}

bool startSession(uint16_t hz) {
  if (gLogging) {
    gLink.sendNak("sessione in corso");
    return false;
  }
  if (!gImu.ok()) {
    gLink.sendNak("sensore non trovato");
    return false;
  }
  if (gImu.whoAmI() != Lsm6ds3::kWhoAmI) {
    gLink.sendNak("WHO_AM_I diverso da 0x69");
    return false;
  }
  if (!Lsm6ds3::supportedRate(hz)) {
    gLink.sendNak("frequenza non disponibile");
    return false;
  }
  if (!gImu.configure(hz) || !gImu.startFifo()) {
    gLink.sendNak("avvio rifiutato");
    return false;
  }
  gOdrHz = hz;
  gSamples = 0;
  gOverflow = 0;
  gUsbDrops = 0;
  gBytesSent = 0;
  gRingHead = 0;
  gRingCount = 0;
  gGapNoted = false;
  for (int i = 0; i < 4; ++i) {
    gHoleIndex[i] = 0xFFFFFFFFu;
  }
  gT0 = millis();
  gLastDrainMs = gT0;
  gLogging = true;
  fillHeader(&gHeader);
  gHeaderPending = !gLink.sendHeader(gHeader);
  sendLiveStatus();
  return true;
}

void clearSession() {
  if (gLogging) {
    gLink.sendNak("sessione in corso");
    return;
  }
  gSamples = 0;
  gOverflow = 0;
  gUsbDrops = 0;
  gBytesSent = 0;
  sendLiveStatus();
}

void drainIfDue() {
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - gLastDrainMs) < gImu.periodMs()) {
    return;
  }
  gLastDrainMs = now;
  if (!gLogging) {
    gImu.readLatest();
    return;
  }
  bool overflow = false;
  gImu.drain(onSample, nullptr, &overflow);
  if (overflow) {
    noteGap();
  }
}

}  // namespace

void setup() {
  holdNinaInReset();
  Serial.begin(115200);
  gImu.begin();
  gOdrHz = gImu.odrHz();
  gLastStatusMs = millis();
  sendLiveStatus();
}

void loop() {
  drainIfDue();
  if (gLogging) {
    sendChunk(false);
  }
  gLink.poll();
  uint16_t hz = 0;
  switch (gLink.takeCommand(&hz)) {
    case UsbCommand::start:
      startSession(hz);
      break;
    case UsbCommand::stop:
      stopSession(true);
      break;
    case UsbCommand::clear:
      clearSession();
      break;
    case UsbCommand::none:
      break;
  }
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - gLastPreviewMs) >= 250) {
    gLastPreviewMs = now;
    int16_t sample[6];
    gImu.latest(sample);
    gLink.sendPreview(sample);
  }
  if (static_cast<uint32_t>(now - gLastStatusMs) >= 1000) {
    gLastStatusMs = now;
    sendLiveStatus();
  }
}
