#include <Arduino.h>
#include <mbed.h>
#include <cstring>

#include "control_http.h"
#include "icesense/engine.h"
#include "icesense/tap.h"
#include "raw_log.h"
#include "report_store.h"
#include "shared.h"
#include "usb_source.h"
#include "wifi_ctl.h"

namespace {

enum State { kReady = 0, kTraining = 1, kResults = 2, kInterrupted = 3 };

icesense::Engine gEngine;
icesense::Report gReport;
icesense::TapDetector gTaps;
char gJson[24576];
char gHttpJson[24576];
rtos::Mutex gJsonMu;
volatile uint32_t gFed = 0;
uint32_t gLiveAt = 0;
rtos::Thread gTrain(osPriorityAboveNormal, 8192, nullptr, "train");
rtos::Thread gLed(osPriorityLow, 2048, nullptr, "led");
volatile bool gLedStop = false;

volatile int gState = kReady;
volatile bool gDone = false;
bool gStart = false;
bool gWipe = false;
uint32_t gStartAt = 0;
bool gM4 = false;
char gError[64] = "";
uint32_t gLastSave = 0;
int gSavedSpins = 0;
int gSavedJumps = 0;
bool gRawBorrow = false;

const char* stateName() {
  switch (gState) {
    case kTraining:
      return "training";
    case kResults:
      return "results";
    case kInterrupted:
      return "interrupted";
    default:
      return "ready";
  }
}

void writeJson(const icesense::Report& report) {
  if (icesense::reportWriteJson(report, gJson, sizeof(gJson)) < 0) {
    strncpy(gJson, "{}", sizeof(gJson) - 1);
  }
}

void refreshJson() {
  gJsonMu.lock();
  writeJson(gReport);
  gJsonMu.unlock();
}

void publishLive() {
  gJsonMu.lock();
  writeJson(gEngine.report());
  gFed = static_cast<uint32_t>(gEngine.sampleCount());
  gJsonMu.unlock();
}

void pullM4() {
  shareInvalidate(shareState(), 160);
  const ShareState* state = shareState();
  gM4 = state->magic == kShareMagic && state->alive == 1;
}

uint32_t submit(uint32_t cmd) {
  pullM4();
  if (!gM4) {
    return 0;
  }
  ShareCmd* command = shareCmd();
  command->cmd = cmd;
  command->arg = 0;
  command->seq += 1;
  const uint32_t seq = command->seq;
  shareClean(command, sizeof(ShareCmd));
  return seq;
}

bool post(uint32_t cmd) {
  const uint32_t seq = submit(cmd);
  if (seq == 0) {
    return false;
  }
  const uint32_t start = millis();
  while (millis() - start < 3000) {
    pullM4();
    if (shareState()->ack == seq) {
      return shareState()->result == 0;
    }
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(2));
  }
  return false;
}

icesense::Sample decode(const RawSample& raw) {
  icesense::Sample sample;
  sample.ax = raw.ax / 2048.f;
  sample.ay = raw.ay / 2048.f;
  sample.az = raw.az / 2048.f;
  sample.gx = raw.gx / 16.384f;
  sample.gy = raw.gy / 16.384f;
  sample.gz = raw.gz / 16.384f;
  sample.gyroSat = raw.gx >= 32767 || raw.gx <= -32767 || raw.gy >= 32767 || raw.gy <= -32767 ||
                   raw.gz >= 32767 || raw.gz <= -32767;
  return sample;
}

void rememberRead(uint32_t index) {
  shareCmd()->readIndex = index;
  shareClean(shareCmd(), sizeof(ShareCmd));
}

void drainRing() {
  shareInvalidate(shareState(), 160);
  ShareState* state = shareState();
  const uint32_t write = state->writeIndex;
  uint32_t read = shareCmd()->readIndex;
  if (write == read) {
    if (state->taps) {
      gEngine.finish();
      gReport = gEngine.report();
      __DMB();
      gDone = true;
    }
    return;
  }
  shareInvalidate(sampleRing(), static_cast<uint32_t>(kRingSamples * sizeof(RawSample)));
  while (read != write && !gDone) {
    const icesense::Sample sample = decode(sampleRing()[read % kRingSamples]);
    gEngine.feed(sample);
    rawWrite(sample);
    ++read;
  }
  rememberRead(read);
  const icesense::Report& live = gEngine.report();
  if (millis() - gLastSave > 10000 || live.spinCount != gSavedSpins || live.jumpCount != gSavedJumps) {
    gReport = live;
    reportSave(gReport, false);
    gLastSave = millis();
    gSavedSpins = live.spinCount;
    gSavedJumps = live.jumpCount;
  }
  shareInvalidate(shareState(), 160);
  if (shareState()->taps) {
    gEngine.finish();
    gReport = gEngine.report();
    reportSave(gReport, false);
    __DMB();
    gDone = true;
  }
}

void trainMain() {
  while (true) {
    rtos::ThisThread::flags_wait_any_for(1, std::chrono::milliseconds(kSourceUsb ? 5 : 200));
    if (gState != kTraining || gDone) {
      continue;
    }
    if (kSourceUsb) {
      if (usbPoll(gEngine, gTaps)) {
        gEngine.finish();
        gReport = gEngine.report();
        publishLive();
        __DMB();
        gDone = true;
      } else if (millis() - gLiveAt >= 400) {
        publishLive();
        gLiveAt = millis();
      }
    } else {
      drainRing();
    }
  }
}

void failStart(const char* message) {
  strncpy(gError, message, sizeof(gError) - 1);
  gState = kReady;
  post(kCmdStop);
  if (!kSourceUsb) {
    reportUnmount();
    if (wifiStart()) {
      qspiReleaseMap();
      httpBegin();
    }
  }
}

void beginTraining() {
  gStart = false;
  gDone = false;
  gEngine.reset();
  gTaps.reset();
  std::memset(&gReport, 0, sizeof(gReport));
  if (kSourceUsb) {
    usbReset();
    gFed = 0;
    gLiveAt = millis();
    usbAckTraining();
    gState = kTraining;
    publishLive();
    post(kCmdStart);
    return;
  }
  if (reportMounted()) {
    reportUnmount();
  }
  wifiStop();
  if (!reportMount()) {
    failStart("flash did not mount");
    return;
  }
  if (gWipe) {
    reportErase();
  }
  gWipe = false;
  rawBegin();
  rememberRead(0);
  if (!reportSave(gEngine.report(), false)) {
    failStart("report was not created");
    return;
  }
  if (!post(kCmdStart)) {
    failStart(gM4 ? "start rejected" : "M4 is not running");
    return;
  }
  gLastSave = millis();
  gSavedSpins = 0;
  gSavedJumps = 0;
  gError[0] = '\0';
  gState = kTraining;
}

void closeTraining() {
  __DMB();
  gState = kResults;
  refreshJson();
  if (kSourceUsb) {
    usbWriteReport(gJson);
    return;
  }
  pullM4();
  rawEnd(gEngine.sampleCount(), gM4 ? shareState()->overflow : 0);
  reportSave(gReport, true);
  reportUnmount();
  post(kCmdStop);
  if (!wifiStart()) {
    NVIC_SystemReset();
  }
  qspiReleaseMap();
  httpBegin();
}

void askStart() {
  if (gState == kTraining) {
    return;
  }
  gWipe = false;
  gStart = true;
  gStartAt = millis() + (kSourceUsb ? 50u : 1000u);
}

void askNew() {
  if (gState == kTraining) {
    return;
  }
  gWipe = true;
  gStart = true;
  gStartAt = millis() + (kSourceUsb ? 50u : 1000u);
}

void ledOff() {
  digitalWrite(LEDR, HIGH);
  digitalWrite(LEDG, HIGH);
  digitalWrite(LEDB, HIGH);
}

void ledMain() {
  // Active-low RGB. USB mode breathes green while it waits and blinks red
  // only while sample bytes are arriving.
  while (true) {
    if (gLedStop || !kSourceUsb) {
      ledOff();
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(50));
      continue;
    }
    const uint32_t now = millis();
    if (usbReceiving(now)) {
      const bool on = ((now / 40) % 2) == 0;
      digitalWrite(LEDR, on ? LOW : HIGH);
      digitalWrite(LEDG, HIGH);
      digitalWrite(LEDB, HIGH);
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }
    const uint32_t phase = now % 2400;
    const uint32_t rise = phase < 1200 ? phase : 2400 - phase;
    const int duty = 2 + static_cast<int>(rise * 14 / 1200);
    for (int step = 0; step < 16; ++step) {
      if (gLedStop || usbReceiving(millis())) {
        break;
      }
      digitalWrite(LEDG, step < duty ? LOW : HIGH);
      digitalWrite(LEDR, HIGH);
      digitalWrite(LEDB, HIGH);
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(1));
    }
  }
}

void enterStandby() {
  // The Arduino core does not link stm32h7xx_hal_pwr.c. Same sequence as
  // HAL_PWR_EnterSTANDBYMode on the dual-core H7: both domains power down
  // on the next deep sleep, and the board wakes with a reset.
  PWR->CPUCR |= PWR_CPUCR_CSSF;
  PWR->CPUCR |= PWR_CPUCR_PDDS_D1 | PWR_CPUCR_PDDS_D2 | PWR_CPUCR_PDDS_D3;
  SCB->SCR |= SCB_SCR_SLEEPDEEP_Msk;
  __DSB();
  __WFI();
}

void powerOff() {
  gLedStop = true;
  ledOff();
  post(kCmdOff);
  wifiStop();
  enterStandby();
}

int readRaw(uint32_t offset, uint8_t* dest, uint32_t cap) {
  uint32_t got = 0;
  if (!rawRead(offset, dest, cap, &got)) {
    return -1;
  }
  return static_cast<int>(got);
}

bool prepareRaw() {
  if (reportMounted()) {
    return true;
  }
  qspiReleaseMap();
  if (!reportMount()) {
    return false;
  }
  gRawBorrow = true;
  return true;
}

HttpSnapshot makeSnapshot() {
  pullM4();
  const ShareState* state = shareState();
  if (gM4 && state->error[0] != '\0') {
    strncpy(gError, state->error, sizeof(gError) - 1);
  }
  HttpSnapshot snapshot = {};
  snapshot.state = stateName();
  snapshot.m4 = gM4;
  snapshot.sensor = gM4 && state->whoami == 0x19;
  snapshot.usb = kSourceUsb;
  snapshot.whoami = gM4 ? static_cast<uint8_t>(state->whoami) : 0;
  snapshot.overflow = gM4 ? state->overflow : 0;
  snapshot.error = gError;
  snapshot.ax = state->ax;
  snapshot.ay = state->ay;
  snapshot.az = state->az;
  snapshot.gx = state->gx;
  snapshot.gy = state->gy;
  snapshot.gz = state->gz;
  if (kSourceUsb) {
    float ax = 0;
    float ay = 0;
    float az = 0;
    float gx = 0;
    float gy = 0;
    float gz = 0;
    if (usbPreview(ax, ay, az, gx, gy, gz)) {
      snapshot.ax = ax;
      snapshot.ay = ay;
      snapshot.az = az;
      snapshot.gx = gx;
      snapshot.gy = gy;
      snapshot.gz = gz;
    }
  }
  gJsonMu.lock();
  std::memcpy(gHttpJson, gJson, sizeof(gHttpJson));
  snapshot.fed = gFed;
  gJsonMu.unlock();
  snapshot.reportJson = gHttpJson;
  snapshot.raw = kRawLog;
  snapshot.rawBytes = rawBytes();
  return snapshot;
}

void waitForM4() {
  std::memset(shareCmd(), 0, sizeof(ShareCmd));
  shareClean(shareCmd(), sizeof(ShareCmd));
  bootM4();
  const uint32_t start = millis();
  while (millis() - start < 3000) {
    pullM4();
    if (gM4) {
      return;
    }
    delay(10);
  }
}

}  // namespace

void setup() {
  pinMode(LEDR, OUTPUT);
  pinMode(LEDG, OUTPUT);
  pinMode(LEDB, OUTPUT);
  ledOff();
  Serial.begin(115200);
  Serial.println(kSourceUsb ? "IceSense app, USB" : "IceSense app, IMU");
  qspiReleaseMap();
  bool open = false;
  if (reportMount() && reportLoad(gReport, open)) {
    gState = open ? kInterrupted : kResults;
  }
  rawNoteSize();
  reportUnmount();
  refreshJson();
  if (!wifiStart()) {
    Serial.println("AP failed");
  } else {
    qspiReleaseMap();
  }
  httpSetHooks(askStart, askNew, powerOff);
  httpSetRaw(readRaw, prepareRaw);
  httpBegin();
  waitForM4();
  gTrain.start(mbed::callback(trainMain));
  if (kSourceUsb) {
    gLed.start(mbed::callback(ledMain));
  }
}

void loop() {
  if (wifiIsUp()) {
    httpPoll(makeSnapshot());
  }
  if (gRawBorrow) {
    reportUnmount();
    gRawBorrow = false;
  }
  if (gStart && millis() >= gStartAt && gState != kTraining) {
    beginTraining();
  }
  if (gDone && gState == kTraining) {
    closeTraining();
  }
  // The USB sender starts each training itself. During a training the train
  // thread owns the serial port, so the command is read only outside it.
  if (kSourceUsb && gState != kTraining && !gStart && usbCommand()) {
    askNew();
  }
  if (httpConsumeReboot()) {
    post(kCmdStop);
    delay(200);
    NVIC_SystemReset();
  }
  if (httpConsumePower()) {
    powerOff();
  }
  if (gState == kTraining) {
    gTrain.flags_set(1);
  }
  rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
}
