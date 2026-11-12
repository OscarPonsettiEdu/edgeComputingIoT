#include <Arduino.h>
#include <WiFi.h>
#include <mbed.h>
#include <cstring>

#include "BlockDevice.h"
#include "control_http.h"
#include "shared_log.h"
#include "stm32h7xx.h"

// The M7 serves the phone. It loads the radio firmware from QSPI, then
// releases that peripheral. The M4 is the only core that programs the log
// after that (AN4760: one QUADSPI mode at a time).

namespace {

constexpr char kSsid[] = "IceSense";
constexpr char kPassword[] = "icesense";

mbed::Ticker gHeartbeat;
mbed::DigitalOut* gRed = nullptr;
mbed::DigitalOut* gGreen = nullptr;
mbed::DigitalOut* gBlue = nullptr;
bool gLedLogging = false;
bool gLogging = false;
bool gApUp = false;
bool gM4Up = false;
char gError[64] = "M4 is not running";

void onBreath() {
  static uint8_t slot = 0;
  static uint8_t duty = 0;
  static int16_t env = 0;
  static int8_t dir = 1;
  if (gRed == nullptr) {
    return;
  }
  if (++slot >= 10) {
    slot = 0;
    env += dir;
    if (env >= 160) {
      dir = -1;
    }
    if (env <= 0) {
      env = 0;
      dir = 1;
    }
    duty = static_cast<uint8_t>(env / 16);
  }
  gRed->write(slot < duty ? 0 : 1);
}

void onBlink() {
  static bool on = false;
  if (gRed == nullptr) {
    return;
  }
  on = !on;
  gRed->write(on ? 0 : 1);
}

void ledOff() {
  if (gRed != nullptr) {
    gRed->write(1);
  }
  if (gGreen != nullptr) {
    gGreen->write(1);
  }
  if (gBlue != nullptr) {
    gBlue->write(1);
  }
}

void ledShow(bool redOn, bool greenOn, bool blueOn) {
  if (gRed != nullptr) {
    gRed->write(redOn ? 0 : 1);
  }
  if (gGreen != nullptr) {
    gGreen->write(greenOn ? 0 : 1);
  }
  if (gBlue != nullptr) {
    gBlue->write(blueOn ? 0 : 1);
  }
}

void ledBootSequence() {
  const bool steps[][3] = {{true, false, false}, {false, true, false}, {false, false, true},
                           {true, true, true}};
  for (const bool (&step)[3] : steps) {
    ledShow(step[0], step[1], step[2]);
    delay(200);
  }
  ledOff();
}

void ledApply(bool logging) {
  gHeartbeat.detach();
  gLedLogging = logging;
  ledOff();
  if (logging) {
    gHeartbeat.attach(mbed::callback(onBlink), std::chrono::milliseconds(100));
  } else {
    gHeartbeat.attach(mbed::callback(onBreath), std::chrono::milliseconds(1));
  }
}

void ledBegin() {
  static mbed::DigitalOut red(PK_5, 1);
  static mbed::DigitalOut green(PK_6, 1);
  static mbed::DigitalOut blue(PK_7, 1);
  gRed = &red;
  gGreen = &green;
  gBlue = &blue;
  ledBootSequence();
  ledApply(false);
}

void ledFollowLogging() {
  if (gLogging != gLedLogging) {
    ledApply(gLogging);
  }
}

void pullState() {
  shareInvalidate(shareState(), sizeof(ShareState));
  gM4Up = shareState()->magic == kShareMagic && shareState()->alive == 1;
}

uint32_t submit(uint32_t cmd, uint32_t arg) {
  if (!gM4Up) {
    pullState();
  }
  if (!gM4Up) {
    return 0;
  }
  ShareCmd* command = shareCmd();
  command->arg = arg;
  command->cmd = cmd;
  command->seq += 1;
  const uint32_t seq = command->seq;
  shareClean(command, sizeof(ShareCmd));
  return seq;
}

bool waitAck(uint32_t seq, uint32_t timeoutMs) {
  const uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    pullState();
    if (shareState()->ack == seq) {
      return true;
    }
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(2));
  }
  return false;
}

bool post(uint32_t cmd, uint32_t arg) {
  const uint32_t seq = submit(cmd, arg);
  return seq != 0 && waitAck(seq, 3000);
}

void copyError(const char* fallback) {
  pullState();
  if (shareState()->error[0] != '\0') {
    strncpy(gError, shareState()->error, sizeof(gError) - 1);
    gError[sizeof(gError) - 1] = '\0';
    return;
  }
  strncpy(gError, fallback, sizeof(gError) - 1);
  gError[sizeof(gError) - 1] = '\0';
}

bool startSession(uint16_t hz, char* error, size_t errorLength) {
  if (!post(kCmdStart, hz) || shareState()->result != 0) {
    copyError(gM4Up ? "start rejected" : "M4 is not running");
    snprintf(error, errorLength, "%s", gError);
    return false;
  }
  gLogging = true;
  return true;
}

void stopSession() {
  // Do not wait for the flash. The M4 accepts the stop on its fast thread
  // and closes the file afterwards. Waiting here blocks every status poll.
  submit(kCmdStop, 0);
}

bool deleteFile() {
  if (!post(kCmdDelete, 0) || shareState()->result != 0) {
    return false;
  }
  return true;
}

uint32_t fileBytes() {
  pullState();
  return shareState()->fileBytes;
}

int readFile(uint32_t offset, uint8_t* dest, size_t cap) {
  if (dest == nullptr || cap == 0 || !post(kCmdRead, offset)) {
    return -1;
  }
  uint32_t got = shareState()->readLen;
  if (got > cap) {
    got = static_cast<uint32_t>(cap);
  }
  if (got > kShareChunk) {
    got = kShareChunk;
  }
  memcpy(dest, shareState()->chunk, got);
  return static_cast<int>(got);
}

void fillSnapshot(HttpSnapshot& snapshot) {
  pullState();
  const ShareState* state = shareState();
  gLogging = gM4Up && state->logging != 0 && state->stopping == 0;
  const uint64_t freeBytes =
      static_cast<uint64_t>(state->freeLo) | (static_cast<uint64_t>(state->freeHi) << 32);
  const uint64_t totalBytes =
      static_cast<uint64_t>(state->totalLo) | (static_cast<uint64_t>(state->totalHi) << 32);
  if (gM4Up && state->error[0] != '\0' && state->mounted == 0) {
    copyError("log partition is not mounted");
  } else if (!gM4Up) {
    strncpy(gError, "M4 is not running", sizeof(gError) - 1);
  } else {
    gError[0] = '\0';
  }
  snapshot.sensorOk = gM4Up && state->whoami == 0x19;
  snapshot.synthetic = gM4Up && state->synthetic != 0;
  snapshot.whoami = static_cast<uint8_t>(state->whoami);
  snapshot.mounted = gM4Up && state->mounted != 0;
  snapshot.mountError = gError;
  snapshot.logging = gM4Up && state->logging != 0;
  snapshot.stopping = gM4Up && state->stopping != 0;
  snapshot.fileReady = gM4Up && state->ready != 0;
  snapshot.odrHz = state->odrHz == 0 ? 1000 : static_cast<uint16_t>(state->odrHz);
  snapshot.samples = state->samples;
  snapshot.overflow = state->overflow;
  snapshot.freeBytes = freeBytes;
  snapshot.totalBytes = totalBytes;
  snapshot.fileBytes = state->fileBytes;
  snapshot.filePresent = gM4Up && state->present != 0;
  snapshot.m4Up = gM4Up;
  snapshot.ax = state->ax;
  snapshot.ay = state->ay;
  snapshot.az = state->az;
  snapshot.gx = state->gx;
  snapshot.gy = state->gy;
  snapshot.gz = state->gz;
}

// Memory-mapped mode holds QUADSPI busy. The M4's indirect writes cannot
// start until the M7 aborts that mode (RM0399, FMODE / BUSY / ABORT).
void releaseQspi() {
  mbed::BlockDevice* root = mbed::BlockDevice::get_default_instance();
  if (root != nullptr) {
    root->deinit();
  }
  if ((RCC->AHB3ENR & RCC_AHB3ENR_QSPIEN) == 0) {
    return;
  }
  QUADSPI->CR |= QUADSPI_CR_ABORT;
  const uint32_t start = millis();
  while ((QUADSPI->SR & QUADSPI_SR_BUSY) != 0 && millis() - start < 200) {
  }
  QUADSPI->CCR &= ~QUADSPI_CCR_FMODE;
  QUADSPI->CR &= ~QUADSPI_CR_EN;
}

void waitForM4() {
  memset(shareCmd(), 0, sizeof(ShareCmd));
  memset(shareState(), 0, sizeof(ShareState));
  shareClean(shareCmd(), sizeof(ShareCmd));
  shareClean(shareState(), sizeof(ShareState));
  bootM4();
  const uint32_t start = millis();
  uint32_t lastPrint = 0;
  while (millis() - start < 15000) {
    pullState();
    if (millis() - lastPrint >= 1000) {
      lastPrint = millis();
      Serial.print("M4 wait stage ");
      Serial.print(shareState()->result);
      Serial.print(" mounted ");
      Serial.print(shareState()->mounted);
      Serial.print(" ");
      Serial.println(shareState()->error);
    }
    if (gM4Up && shareState()->result == 0 && shareState()->mounted != 0) {
      Serial.println("M4 logging core up");
      return;
    }
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(10));
  }
  Serial.print("M4 did not start, boot ");
  Serial.print(static_cast<unsigned long>(CM4_BINARY_START), HEX);
  Serial.print(" magic ");
  Serial.print(shareState()->magic, HEX);
  Serial.print(" stage ");
  Serial.print(shareState()->result);
  Serial.print(" ");
  Serial.println(shareState()->error);
}

}  // namespace

void setup() {
  ledBegin();
  Serial.begin(115200);
  Serial.println("IceSense logger, core M7, log on M4");

  WiFi.config(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
              IPAddress(255, 255, 255, 0));
  const int ap = WiFi.beginAP(kSsid, kPassword);
  gApUp = ap == WL_AP_LISTENING;
  if (gApUp) {
    httpSetHooks(startSession, stopSession);
    httpSetStorage(deleteFile, fileBytes, readFile);
    httpBegin();
    Serial.print("AP ");
    Serial.print(kSsid);
    Serial.print(" ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.print("AP failed, code ");
    Serial.println(ap);
  }

  // The firmware is in the radio now. Hand the flash to the M4.
  releaseQspi();
  waitForM4();
}

void loop() {
  if (gApUp) {
    HttpSnapshot snapshot = {};
    fillSnapshot(snapshot);
    httpPoll(snapshot);
  }
  if (httpConsumeReboot()) {
    post(kCmdStop, 0);
    Serial.println("reboot");
    delay(400);
    NVIC_SystemReset();
  }
  if (!gM4Up) {
    pullState();
  }
  ledFollowLogging();
  rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
}
