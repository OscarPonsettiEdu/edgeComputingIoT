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
// The report without its events: totals, times, cadence. Events are read from
// flash on demand, so these buffers do not grow with the training.
char gJson[4096];
char gHttpJson[4096];
uint32_t gSid = 0;
// The Wi-Fi still uses the QSPI for a moment after it starts: a mount right
// then fails with -4001 and leaves the driver unusable until a reset. So the
// flash is mounted kMountDelayMs after every Wi-Fi start.
constexpr uint32_t kMountDelayMs = 5000;
uint32_t gMountAt = 0;
rtos::Mutex gJsonMu;
volatile uint32_t gFed = 0;
uint32_t gLiveAt = 0;
rtos::Thread gTrain(osPriorityAboveNormal, 8192, nullptr, "train");
rtos::Thread gLed(osPriorityLow, 2048, nullptr, "led");
volatile bool gLedStop = false;

volatile int gState = kReady;
volatile bool gDone = false;
volatile bool gStopAsk = false;
// The last training ended with three toe taps, for the phone announcement.
volatile bool gEndedByTaps = false;
// USB build: the next training waits for the three taps in the log, like the
// sensor build. Only ICESNEW from the sender starts at once, for old logs.
bool gWaitTaps = true;
bool gStart = false;
uint32_t gStartAt = 0;
bool gM4 = false;
char gError[64] = "";
uint32_t gLastSave = 0;
int gSavedSpins = 0;
int gSavedJumps = 0;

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

void mountLater() { gMountAt = millis() + kMountDelayMs; }

// Mounts the flash once the Wi-Fi has let go of the QSPI.
bool mountNow() {
  if (reportMounted()) {
    return true;
  }
  while (gMountAt != 0 && static_cast<int32_t>(millis() - gMountAt) < 0) {
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(20));
  }
  gMountAt = 0;
  qspiReleaseMap();
  return reportMount();
}

void writeJson(const icesense::Report& report) {
  if (icesense::reportWriteJson(report, gSid, reportEvents(), gJson, sizeof(gJson)) < 0) {
    strncpy(gJson, "{}", sizeof(gJson) - 1);
  }
}

// Every finished event goes to the end of report.log at once.
void storeEvents() {
  icesense::Event event;
  while (gEngine.takeEvent(event)) {
    reportAppend(event);
  }
}

// /events?from=N for the page: the stored events from N on, as many as fit.
int eventsJson(int from, char* dest, int cap) {
  const int total = reportEvents();
  int used = snprintf(dest, cap, "{\"sid\":%lu,\"from\":%d,\"total\":%d,\"ev\":[",
                      static_cast<unsigned long>(gSid), from, total);
  icesense::Event batch[8];
  bool first = true;
  int at = from;
  while (at < total) {
    const int got = reportReadEvents(at, batch, 8);
    if (got <= 0) {
      break;
    }
    for (int i = 0; i < got; ++i) {
      char one[512];
      const int n = icesense::eventWriteJson(batch[i], true, one, sizeof(one));
      if (n < 0) {
        continue;
      }
      if (used + n + 4 >= cap) {
        at = total;
        break;
      }
      if (!first) {
        dest[used++] = ',';
      }
      memcpy(dest + used, one, static_cast<size_t>(n));
      used += n;
      first = false;
    }
    at += got;
  }
  used += snprintf(dest + used, cap - used, "]}");
  return used;
}

// The whole report: the summary, then every stored event grouped by kind,
// read back from flash. The USB sender gets it after each training and the
// page downloads it as report.json. Main thread only: the copy of the summary
// is taken under the lock, so a slow Wi-Fi client never holds the train thread.
char gFullJson[4096];

void writeFullReport(Print& out) {
  gJsonMu.lock();
  std::memcpy(gFullJson, gJson, sizeof(gFullJson));
  gJsonMu.unlock();
  gFullJson[sizeof(gFullJson) - 1] = '\0';
  const size_t len = strlen(gFullJson);
  out.write(reinterpret_cast<const uint8_t*>(gFullJson), len > 0 ? len - 1 : 0);
  const char* names[4] = {"pauses", "spins", "jumps", "falls"};
  const int total = reportEvents();
  for (int kind = 1; kind <= 4; ++kind) {
    out.print(",\"");
    out.print(names[kind - 1]);
    out.print("\":[");
    bool first = true;
    icesense::Event batch[8];
    for (int at = 0; at < total;) {
      const int got = reportReadEvents(at, batch, 8);
      if (got <= 0) {
        break;
      }
      for (int i = 0; i < got; ++i) {
        if (static_cast<int>(batch[i].kind) != kind) {
          continue;
        }
        char one[512];
        if (icesense::eventWriteJson(batch[i], false, one, sizeof(one)) < 0) {
          continue;
        }
        if (!first) {
          out.print(",");
        }
        out.print(one);
        first = false;
      }
      at += got;
    }
    out.print("]");
  }
  out.print("}");
}

void printFullReport() {
  Serial.print("REPORT\n");
  writeFullReport(Serial);
  Serial.print("\nEND\n");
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

// Feeds what arrived since the last wake. True when the source ended the
// training: 'E' from the USB sender, or three toe taps.
bool feedSource() {
  if (kSourceUsb) {
    return usbPoll(gEngine, gTaps);
  }
  shareInvalidate(shareState(), 160);
  // Read before the ring: the M4 raises it after its last sample, so the
  // drain below still gets every sample up to the taps.
  const bool taps = shareState()->taps != 0;
  __DMB();
  const uint32_t write = shareState()->writeIndex;
  uint32_t read = shareCmd()->readIndex;
  if (read != write) {
    shareInvalidate(sampleRing(), static_cast<uint32_t>(kRingSamples * sizeof(RawSample)));
    while (read != write) {
      const RawSample& raw = sampleRing()[read % kRingSamples];
      gEngine.feed(decode(raw));
      storeEvents();
      rawWrite(raw);
      ++read;
    }
    rememberRead(read);
  }
  return taps;
}

// First sample of the toe taps that ended the training, minus a margin, or -1
// when 'E' or Stop ended it.
int endTapCut() {
  if (kSourceUsb) {
    return usbTapCut();
  }
  shareInvalidate(shareState(), 160);
  return shareState()->taps != 0 ? shareState()->tapCut : -1;
}

// Both sources run the same training: the report goes to flash every 10 s and
// on every new spin or jump, the page gets the live report every 0.4 s.
void trainMain() {
  while (true) {
    rtos::ThisThread::flags_wait_any_for(1, std::chrono::milliseconds(kSourceUsb ? 5 : 200));
    if (gState != kTraining || gDone) {
      continue;
    }
    const bool ended = feedSource() || gStopAsk;
    storeEvents();
    if (ended) {
      // The first tap that ends a training can confirm a stride.
      const int cut = endTapCut();
      if (cut >= 0) {
        gEngine.dropStridesFrom(cut);
        gEndedByTaps = true;
      }
      gEngine.finish();
      storeEvents();
      gReport = gEngine.report();
      publishLive();
      __DMB();
      gDone = true;
      continue;
    }
    const icesense::Report& live = gEngine.report();
    if (millis() - gLastSave > 10000 || live.spinCount != gSavedSpins || live.jumpCount != gSavedJumps) {
      gReport = live;
      reportSave(gReport, false, gSid);
      gLastSave = millis();
      gSavedSpins = live.spinCount;
      gSavedJumps = live.jumpCount;
    }
    if (millis() - gLiveAt >= 400) {
      publishLive();
      gLiveAt = millis();
    }
  }
}

void failStart(const char* message) {
  strncpy(gError, message, sizeof(gError) - 1);
  if (kSourceUsb) {
    Serial.print("ERROR ");
    Serial.print(message);
    Serial.print(" (flash ");
    Serial.print(reportMountError());
    Serial.println(")");
  }
  gState = kReady;
  post(kCmdStop);
  if (!kLive) {
    reportUnmount();
    if (wifiStart()) {
      qspiReleaseMap();
      httpBegin();
    }
    mountLater();
  }
}

void beginTraining() {
  gStart = false;
  gDone = false;
  gStopAsk = false;
  gEndedByTaps = false;
  gEngine.reset();
  gTaps.reset();
  std::memset(&gReport, 0, sizeof(gReport));
  // The product turns the radio off on the ice, and the flash must let go of
  // the QSPI while it does. The live build keeps both on.
  if (!kLive) {
    reportUnmount();
    wifiStop();
  }
  if (!mountNow()) {
    failStart("flash did not mount");
    return;
  }
  // A new training starts a new event list: the old report always goes.
  reportErase();
  ++gSid;
  rememberRead(0);
  if (!reportSave(gEngine.report(), false, gSid)) {
    failStart("report was not created");
    return;
  }
  // The USB build has no sensor: its M4 only acknowledges.
  if (!post(kCmdStart) && !kSourceUsb) {
    failStart(gM4 ? "start rejected" : "M4 is not running");
    return;
  }
  if (kSourceUsb) {
    usbReset(gWaitTaps);
    usbAckTraining();
  }
  gFed = 0;
  gLiveAt = millis();
  gLastSave = millis();
  gSavedSpins = 0;
  gSavedJumps = 0;
  gError[0] = '\0';
  // Both builds keep the raw log when it is on: every sample the engine gets.
  pullM4();
  rawBegin(kSourceUsb || !gM4 ? 0 : static_cast<uint8_t>(shareState()->whoami));
  publishLive();
  gState = kTraining;
}

void closeTraining() {
  __DMB();
  // Cancel before the three taps: nothing was measured, back to Ready. A USB
  // stream that ends with 'E' still gets its (empty) report back.
  if (gEngine.sampleCount() == 0 && (gStopAsk || !kSourceUsb)) {
    post(kCmdStop);
    rawDiscard();
    reportErase();
    std::memset(&gReport, 0, sizeof(gReport));
    gState = kReady;
    refreshJson();
    return;
  }
  pullM4();
  rawEnd(!kSourceUsb && gM4 ? shareState()->overflow : 0);
  reportSave(gReport, true, gSid);
  post(kCmdStop);
  gState = kResults;
  refreshJson();
  if (kSourceUsb) {
    printFullReport();
  }
  if (!kLive) {
    reportUnmount();
    if (!wifiStart()) {
      NVIC_SystemReset();
    }
    qspiReleaseMap();
    httpBegin();
    mountLater();
  }
}

void askStop() {
  if (gState == kTraining) {
    gStopAsk = true;
  }
}

void askStart() {
  if (gState == kTraining) {
    return;
  }
  gWaitTaps = true;
  gStart = true;
  gStartAt = millis() + (kSourceUsb ? 50u : 1000u);
}

void askNew() {
  if (gState == kTraining) {
    return;
  }
  gStart = true;
  gStartAt = millis() + (kSourceUsb ? 50u : 1000u);
}

// New training session from the page: waits for the taps, as with the sensor.
void askNewPage() {
  gWaitTaps = true;
  askNew();
}

void ledOff() {
  digitalWrite(LEDR, HIGH);
  digitalWrite(LEDG, HIGH);
  digitalWrite(LEDB, HIGH);
}

// Active-low RGB. The LED breathes while the board is on, so the build can be
// told at a glance: blue with the sensor (the ice), red on the USB build
// (hardware in the loop). The USB build also blinks fast while sample bytes
// arrive.
void ledMain() {
  const int pin = kSourceUsb ? LEDR : LEDB;
  while (true) {
    if (gLedStop) {
      ledOff();
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(50));
      continue;
    }
    const uint32_t now = millis();
    if (kSourceUsb && usbReceiving(now)) {
      const bool on = ((now / 40) % 2) == 0;
      ledOff();
      digitalWrite(pin, on ? LOW : HIGH);
      rtos::ThisThread::sleep_for(std::chrono::milliseconds(10));
      continue;
    }
    const uint32_t phase = now % 2400;
    const uint32_t rise = phase < 1200 ? phase : 2400 - phase;
    const int duty = 2 + static_cast<int>(rise * 14 / 1200);
    for (int step = 0; step < 16; ++step) {
      if (gLedStop || (kSourceUsb && usbReceiving(millis()))) {
        break;
      }
      ledOff();
      digitalWrite(pin, step < duty ? LOW : HIGH);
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

bool prepareRaw() {
  return gState != kTraining && reportMounted();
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
  snapshot.live = kLive;
  snapshot.flash = reportMounted();
  snapshot.waiting = gState == kTraining && (kSourceUsb ? usbWaiting() : gM4 && state->waiting != 0);
  snapshot.tapEnd = gEndedByTaps;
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
  snapshot.rawNote = rawNote();
  snapshot.sid = gSid;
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
  Serial.print(kSourceUsb ? "IceSense app, USB" : "IceSense app, IMU");
  Serial.println(kLive ? ", live" : "");
  // Tested order on the shared QSPI: mount once before the Wi-Fi, let go,
  // start the Wi-Fi (it reads its firmware from the QSPI), release the map,
  // mount again. Mounting after the Wi-Fi without the first mount fails with
  // -4001. Then the flash stays mounted: the page reads the events from it.
  qspiReleaseMap();
  bool open = false;
  if (reportMount() && reportLoad(gReport, open, gSid)) {
    gState = open ? kInterrupted : kResults;
  }
  rawNoteSize();
  reportUnmount();
  if (!wifiStart()) {
    Serial.println("AP failed");
  }
  qspiReleaseMap();
  mountLater();
  refreshJson();
  httpSetHooks(askStart, askNewPage, powerOff);
  httpSetStop(askStop);
  httpSetRaw(rawStream, prepareRaw);
  httpSetFull(writeFullReport);
  httpSetEvents(eventsJson);
  httpBegin();
  waitForM4();
  gTrain.start(mbed::callback(trainMain));
  gLed.start(mbed::callback(ledMain));
}

void loop() {
  if (wifiIsUp()) {
    httpPoll(makeSnapshot());
  }
  if (gMountAt != 0 && static_cast<int32_t>(millis() - gMountAt) >= 0 && gState != kTraining) {
    mountNow();
  }
  if (gStart && millis() >= gStartAt && gState != kTraining) {
    beginTraining();
  }
  if (gDone && gState == kTraining) {
    closeTraining();
  }
  // The USB sender starts each training itself. During a training the train
  // thread owns the serial port, so the command is read only outside it.
  if (kSourceUsb && gState != kTraining && !gStart) {
    const UsbCmd cmd = usbCommand();
    if (cmd == UsbCmd::New || cmd == UsbCmd::NewTaps) {
      gWaitTaps = cmd == UsbCmd::NewTaps;
      askNew();
    } else if (cmd == UsbCmd::Get) {
      Serial.print("FLASH ");
      Serial.print(reportMounted() ? "mounted" : "not mounted");
      Serial.print(" ");
      Serial.println(reportMountError());
      printFullReport();
    }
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
