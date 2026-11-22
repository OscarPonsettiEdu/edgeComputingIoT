#include <Arduino.h>
#include <mbed.h>
#include <cstring>

#include "stm32h7xx.h"

#include "icesense/tap.h"
#include "mpu6886.h"
#include "shared.h"

// The M4 reads the MPU-6886 at 500 Hz, or stays idle when this image is the
// USB hardware-in-the-loop build. Toe taps are detected here and the M7 is
// the core that turns the radio back on.

namespace {

Mpu6886 gImu;
icesense::TapDetector gTaps;
rtos::Thread gDrain(osPriorityHigh, 4096, nullptr, "fifo");
rtos::Mutex& drainLock() {
  static rtos::Mutex lock;
  return lock;
}

volatile bool gTraining = false;
// From Start to the third toe tap the M4 only listens for the taps.
volatile bool gWaiting = false;
bool gStop = false;
uint32_t gLastPreview = 0;
uint32_t gBlockMark = 0;

void publish() {
  ShareState* state = shareState();
  state->alive = 1;
  state->training = gTraining ? 1u : 0u;
  state->whoami = gImu.whoAmI();
  float ax = 0, ay = 0, az = 0, gx = 0, gy = 0, gz = 0;
  gImu.latest(ax, ay, az, gx, gy, gz);
  state->ax = ax;
  state->ay = ay;
  state->az = az;
  state->gx = gx;
  state->gy = gy;
  state->gz = gz;
  state->magic = kShareMagic;
  __DMB();
}

void fail(const char* message) {
  ShareState* state = shareState();
  state->result = 1;
  strncpy(state->error, message, sizeof(state->error) - 1);
  state->error[sizeof(state->error) - 1] = '\0';
}

uint32_t cmdSeq() { return *reinterpret_cast<volatile uint32_t*>(&shareCmd()->seq); }
uint32_t cmdOp() { return *reinterpret_cast<volatile uint32_t*>(&shareCmd()->cmd); }
uint32_t readCursor() { return *reinterpret_cast<volatile uint32_t*>(&shareCmd()->readIndex); }

void pushRaw(const int16_t sample[6]) {
  ShareState* state = shareState();
  const uint32_t write = state->writeIndex;
  const uint32_t read = readCursor();
  if (write - read >= static_cast<uint32_t>(kRingSamples)) {
    state->overflow += 1;
    return;
  }
  RawSample& slot = sampleRing()[write % kRingSamples];
  slot.ax = sample[0];
  slot.ay = sample[1];
  slot.az = sample[2];
  slot.gx = sample[3];
  slot.gy = sample[4];
  slot.gz = sample[5];
  __DMB();
  state->writeIndex = write + 1;
  state->sampleCount += 1;
  if (state->writeIndex - gBlockMark >= static_cast<uint32_t>(kBlockSamples)) {
    gBlockMark = state->writeIndex;
    state->blockSeq += 1;
  }
}

void onSample(const int16_t sample[6], void*) {
  icesense::TapSample tap;
  tap.ax = sample[0] / 2048.f;
  tap.ay = sample[1] / 2048.f;
  tap.az = sample[2] / 2048.f;
  tap.gx = sample[3] / 16.384f;
  tap.gy = sample[4] / 16.384f;
  tap.gz = sample[5] / 16.384f;
  if (gWaiting) {
    // Nothing reaches the M7 before the three taps that start the training.
    if (gTaps.feed(tap)) {
      gTaps.reset();
      gWaiting = false;
      shareState()->waiting = 0;
    }
    return;
  }
  pushRaw(sample);
  // A training started by three taps ends with three more, in every build.
  // The M7 takes the strides confirmed by those taps out of the report from tapCut on.
  if (gTaps.feed(tap)) {
    const int32_t delivered = static_cast<int32_t>(shareState()->writeIndex);
    shareState()->tapCut = delivered - 1 - gTaps.sinceFirst() - icesense::TapDetector::kCutMargin;
    __DMB();
    shareState()->taps = 1;
    gTraining = false;
  }
}

void pullFifo() {
  for (int pass = 0; pass < 8 && gTraining; ++pass) {
    bool overflow = false;
    const int popped = gImu.drain(onSample, nullptr, &overflow);
    if (overflow) {
      shareState()->overflow += 1;
    }
    if (popped == 0) {
      break;
    }
  }
}

void drainLoop() {
  while (true) {
    if (gTraining && !kSourceUsb) {
      drainLock().lock();
      if (gTraining) {
        pullFifo();
      }
      drainLock().unlock();
    }
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(20));
  }
}

bool startTraining() {
  if (gTraining) {
    fail("session already open");
    return false;
  }
  gTaps.reset();
  gWaiting = false;
  shareState()->taps = 0;
  shareState()->tapCut = -1;
  shareState()->waiting = 0;
  shareState()->overflow = 0;
  shareState()->writeIndex = 0;
  shareState()->sampleCount = 0;
  gBlockMark = 0;
  if (kSourceUsb) {
    gTraining = true;
    shareState()->result = 0;
    shareState()->error[0] = '\0';
    return true;
  }
  if (!gImu.ok()) {
    fail("sensor missing");
    return false;
  }
  if (!gImu.configure(icesense::TapDetector::kRateHz) || !gImu.startFifo()) {
    fail("FIFO did not start");
    return false;
  }
  gWaiting = true;
  shareState()->waiting = 1;
  gTraining = true;
  shareState()->result = 0;
  shareState()->error[0] = '\0';
  return true;
}

void enterStandby() {
  PWR->CPU2CR |= PWR_CPU2CR_CSSF;
  PWR->CPU2CR |= PWR_CPU2CR_PDDS_D1 | PWR_CPU2CR_PDDS_D2 | PWR_CPU2CR_PDDS_D3;
  SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
  __DSB();
  __WFI();
}

void stopTraining() {
  gTraining = false;
  gWaiting = false;
  shareState()->waiting = 0;
  drainLock().lock();
  if (!kSourceUsb && gImu.ok()) {
    gImu.stopFifo();
    pullFifo();
  }
  drainLock().unlock();
  gStop = false;
}

void service() {
  ShareState* state = shareState();
  __DMB();
  const uint32_t seq = cmdSeq();
  if (seq == state->ack) {
    return;
  }
  const uint32_t op = cmdOp();
  state->result = 0;
  if (op == kCmdStart) {
    startTraining();
  } else if (op == kCmdStop) {
    stopTraining();
  } else if (op == kCmdOff) {
    state->ack = seq;
    __DMB();
    enterStandby();
  }
  state->ack = seq;
  __DMB();
}

}  // namespace

void setup() {
  ShareState* state = shareState();
  std::memset(state, 0, sizeof(ShareState));
  state->magic = kShareMagic;
  state->alive = 1;
  state->result = 2;
  strncpy(state->error, "m4", sizeof(state->error) - 1);
  __DMB();
  if (!kSourceUsb) {
    gImu.begin();
  }
  state->result = 0;
  state->error[0] = '\0';
  publish();
  gDrain.start(mbed::callback(drainLoop));
}

void loop() {
  service();
  if (gStop) {
    stopTraining();
  }
  if (!gTraining && !kSourceUsb && gImu.ok() && millis() - gLastPreview >= 100) {
    gLastPreview = millis();
    gImu.readLatest();
  }
  publish();
  rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
}
