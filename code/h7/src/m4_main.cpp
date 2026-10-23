#include <Arduino.h>
#include <mbed.h>
#include <cstring>

#include "mpu6886.h"
#include "session_log.h"
#include "shared_log.h"

// The M4 owns the sensor stand-in and the QSPI log. The M7 never programs
// the flash, so a write cannot stall the Wi-Fi driver.

namespace {

Mpu6886 gImu;
bool gLogging = false;
bool gSynthetic = false;
uint16_t gOdrHz = 1000;
bool gStopForSpace = false;
bool gRingFull = false;
uint64_t gIdleFree = 0;
uint64_t gIdleTotal = 0;
uint32_t gLastSpaceMs = 0;

void publishSpace(uint64_t freeBytes, uint64_t totalBytes) {
  ShareState* state = shareState();
  state->freeLo = static_cast<uint32_t>(freeBytes);
  state->freeHi = static_cast<uint32_t>(freeBytes >> 32);
  state->totalLo = static_cast<uint32_t>(totalBytes);
  state->totalHi = static_cast<uint32_t>(totalBytes >> 32);
}

void refreshSpace(bool force) {
  const uint32_t now = millis();
  if (!force && now - gLastSpaceMs < 1000) {
    return;
  }
  gLastSpaceMs = now;
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  if (!sessionLog.space(&freeBytes, &totalBytes)) {
    return;
  }
  gIdleFree = freeBytes;
  gIdleTotal = totalBytes;
  publishSpace(freeBytes, totalBytes);
}

void publish() {
  ShareState* state = shareState();
  const bool present = sessionLog.fileExists();
  const uint32_t bytes = present || gLogging ? sessionLog.fileSize() : 0;
  uint64_t shownFree = gIdleFree;
  if (gLogging && shownFree > 0) {
    const uint64_t used = static_cast<uint64_t>(sessionLog.sampleCount()) * 12u + sizeof(IcesHeader);
    shownFree = shownFree > used ? shownFree - used : 0;
  }
  state->alive = 1;
  state->logging = gLogging ? 1u : 0u;
  state->mounted = sessionLog.mounted() ? 1u : 0u;
  state->present = (present || gLogging) ? 1u : 0u;
  state->ready = (!gLogging && present && bytes > sizeof(IcesHeader)) ? 1u : 0u;
  state->synthetic = gSynthetic ? 1u : 0u;
  state->samples = gLogging ? sessionLog.sampleCount() : 0;
  state->overflow = gLogging ? sessionLog.overflowCount() : 0;
  if (!gLogging) {
    uint32_t storedSamples = 0;
    uint32_t storedOverflow = 0;
    if (sessionLog.storedCounts(&storedSamples, &storedOverflow)) {
      state->samples = storedSamples;
      state->overflow = storedOverflow;
    }
  }
  state->fileBytes = bytes;
  state->odrHz = gLogging ? sessionLog.odrHz() : gOdrHz;
  state->whoami = gImu.whoAmI();
  publishSpace(gLogging ? shownFree : gIdleFree, gIdleTotal);
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
  gImu.latest(ax, ay, az, gx, gy, gz);
  state->ax = ax;
  state->ay = ay;
  state->az = az;
  state->gx = gx;
  state->gy = gy;
  state->gz = gz;
  if (!sessionLog.mounted()) {
    strncpy(state->error, sessionLog.mountError(), sizeof(state->error) - 1);
    state->error[sizeof(state->error) - 1] = '\0';
  }
  state->magic = kShareMagic;
  __DMB();
}

void fail(const char* message) {
  ShareState* state = shareState();
  state->result = 1;
  strncpy(state->error, message, sizeof(state->error) - 1);
  state->error[sizeof(state->error) - 1] = '\0';
}

void onSample(const int16_t sample[6], void*) {
  if (!sessionLog.pushSample(sample)) {
    gRingFull = true;
  }
}

void drainFifo() {
  bool overflow = false;
  gImu.drain(onSample, nullptr, &overflow);
  if (overflow) {
    sessionLog.noteOverflow();
  }
  if (gRingFull) {
    sessionLog.noteOverflow();
    gRingFull = false;
  }
  if (!sessionLog.flush(false)) {
    gStopForSpace = true;
  }
}

void stopSession() {
  if (!gLogging) {
    return;
  }
  gLogging = false;
  if (gSynthetic) {
    gImu.stopSimulatedFifo();
  }
  drainFifo();
  if (gSynthetic) {
    gImu.endSimulatedFifo();
  } else {
    gImu.stopFifo();
  }
  sessionLog.stop();
  gStopForSpace = false;
  gRingFull = false;
  refreshSpace(true);
}

bool startSession(uint16_t hz) {
  if (!gImu.ok() && !gSynthetic) {
    fail("sensor missing");
    return false;
  }
  if (!sessionLog.mounted()) {
    fail(sessionLog.mountError());
    return false;
  }
  if (gLogging) {
    fail("session already open");
    return false;
  }
  if (sessionLog.fileExists() && !sessionLog.removeFile()) {
    fail("log already present");
    return false;
  }
  if (!Mpu6886::supportedRate(hz)) {
    fail("invalid rate");
    return false;
  }
  refreshSpace(true);
  if (gIdleFree < SessionLog::kMinFreeBytes + SessionLog::kChunkBytes) {
    fail("not enough space");
    return false;
  }
  uint16_t gyroBw = 0;
  uint16_t accelBw = 0;
  if (!Mpu6886::bandwidthFor(hz, gyroBw, accelBw)) {
    fail("invalid rate");
    return false;
  }
  if (gSynthetic) {
    if (!sessionLog.start(hz, 0, gyroBw, accelBw) || !gImu.startSimulatedFifo(hz)) {
      sessionLog.stop();
      sessionLog.removeFile();
      gImu.endSimulatedFifo();
      fail("simulated FIFO did not start");
      return false;
    }
  } else if (!gImu.configure(hz) || !sessionLog.start(hz, gImu.whoAmI(), gyroBw, accelBw) ||
             !gImu.startFifo()) {
    sessionLog.stop();
    sessionLog.removeFile();
    fail("FIFO did not start");
    return false;
  }
  gOdrHz = hz;
  gStopForSpace = false;
  gRingFull = false;
  gLogging = true;
  shareState()->result = 0;
  shareState()->error[0] = '\0';
  return true;
}

void readChunk(uint32_t offset) {
  ShareState* state = shareState();
  state->readLen = 0;
  if (gLogging) {
    return;
  }
  FILE* input = fopen(SessionLog::kPath, "rb");
  if (input == nullptr) {
    return;
  }
  if (fseek(input, static_cast<long>(offset), SEEK_SET) == 0) {
    state->readLen = static_cast<uint32_t>(fread(state->chunk, 1, kShareChunk, input));
  }
  fclose(input);
}

void service() {
  ShareCmd* cmd = shareCmd();
  ShareState* state = shareState();
  __DMB();
  if (cmd->seq == state->ack) {
    return;
  }
  const uint32_t op = cmd->cmd;
  const uint32_t arg = cmd->arg;
  const uint32_t seq = cmd->seq;
  state->result = 0;
  if (op == kCmdStart) {
    startSession(static_cast<uint16_t>(arg));
  } else if (op == kCmdStop) {
    stopSession();
  } else if (op == kCmdDelete) {
    if (gLogging || !sessionLog.removeFile()) {
      fail("file not removed");
    }
  } else if (op == kCmdRead) {
    readChunk(arg);
  }
  state->ack = seq;
  __DMB();
}

}  // namespace

void setup() {
  ShareState* state = shareState();
  state->magic = kShareMagic;
  state->alive = 1;
  state->result = 2;
  strncpy(state->error, "m4 mount", sizeof(state->error) - 1);
  __DMB();

  // The chip is not connected. Probing it from the M4 holds the bus.
  gSynthetic = true;
  sessionLog.mount();
  refreshSpace(true);
  state->result = 0;
  state->error[0] = '\0';
  publish();
}

void loop() {
  service();
  if (gLogging) {
    drainFifo();
    if (gStopForSpace) {
      stopSession();
    } else if (gIdleFree > 0) {
      const uint64_t used = static_cast<uint64_t>(sessionLog.sampleCount()) * 12u + sizeof(IcesHeader);
      const uint64_t left = gIdleFree > used ? gIdleFree - used : 0;
      if (left < SessionLog::kMinFreeBytes) {
        stopSession();
      }
    }
  } else {
    refreshSpace(false);
  }
  publish();
  rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
}
