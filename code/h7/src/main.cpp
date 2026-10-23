#include <Arduino.h>
#include <WiFi.h>
#include <mbed.h>

#include "control_http.h"
#include "mpu6886.h"
#include "session_log.h"

// Steps 0 and 1 of the Portenta plan run on the M7. The M4 is not booted:
// starting it before a clean 500 Hz log only adds a second image.

namespace {

constexpr char kSsid[] = "IceSense";
constexpr char kPassword[] = "icesense";

Mpu6886 gImu;
mbed::Ticker gTicker;
volatile bool gFifoDue = false;
bool gLogging = false;
bool gApUp = false;
uint16_t gOdrHz = 1000;
uint32_t gLastPreviewMs = 0;
uint32_t gLastReportMs = 0;
bool gStopForSpace = false;
bool gRingFull = false;

void onFifoTick() { gFifoDue = true; }

void armTimer(uint16_t odrHz) {
  gTicker.detach();
  gFifoDue = false;
  gTicker.attach(mbed::callback(onFifoTick),
                 std::chrono::microseconds(Mpu6886::timerPeriodUs(odrHz)));
}

void onSample(const int16_t sample[6], void* /*context*/) {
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
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  if (sessionLog.space(&freeBytes, &totalBytes) && freeBytes < SessionLog::kMinFreeBytes) {
    gStopForSpace = true;
  }
}

void refreshPreview() {
  if (!gImu.ok()) {
    return;
  }
  const uint32_t now = millis();
  if (now - gLastPreviewMs < 50) {
    return;
  }
  gLastPreviewMs = now;
  gImu.readLatest();
}

void fillSnapshot(HttpSnapshot& snapshot) {
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  sessionLog.space(&freeBytes, &totalBytes);
  snapshot.sensorOk = gImu.ok();
  snapshot.whoami = gImu.whoAmI();
  snapshot.mounted = sessionLog.mounted();
  snapshot.mountError = sessionLog.mountError();
  snapshot.logging = gLogging;
  snapshot.fileReady = !gLogging && sessionLog.fileExists() && sessionLog.fileSize() > sizeof(IcesHeader);
  snapshot.odrHz = gLogging ? sessionLog.odrHz() : gOdrHz;
  uint32_t storedSamples = 0;
  uint32_t storedOverflow = 0;
  if (sessionLog.storedCounts(&storedSamples, &storedOverflow)) {
    snapshot.samples = storedSamples;
    snapshot.overflow = storedOverflow;
  }
  snapshot.freeBytes = freeBytes;
  snapshot.totalBytes = totalBytes;
  snapshot.fileBytes = sessionLog.fileSize();
  gImu.latest(snapshot.ax, snapshot.ay, snapshot.az, snapshot.gx, snapshot.gy, snapshot.gz);
}

void stopSession() {
  if (!gLogging) {
    return;
  }
  gLogging = false;
  gTicker.detach();
  gFifoDue = false;
  drainFifo();
  sessionLog.stop();
  const uint16_t loggedOdr = gOdrHz;
  gImu.configure(loggedOdr);
  gStopForSpace = false;
  gRingFull = false;
  Serial.print("stop samples=");
  Serial.print(sessionLog.sampleCount());
  Serial.print(" overflow=");
  Serial.println(sessionLog.overflowCount());
}

bool startSession(uint16_t hz, char* error, size_t errorLength) {
  auto fail = [&](const char* message) {
    snprintf(error, errorLength, "%s", message);
    return false;
  };
  if (!gImu.ok()) {
    return fail("sensore assente");
  }
  if (!sessionLog.mounted()) {
    return fail(sessionLog.mountError());
  }
  if (gLogging) {
    return fail("sessione gia aperta");
  }
  if (sessionLog.fileExists()) {
    return fail("log gia presente");
  }
  if (!Mpu6886::supportedRate(hz)) {
    return fail("frequenza non valida");
  }
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  if (!sessionLog.space(&freeBytes, &totalBytes) ||
      freeBytes < SessionLog::kMinFreeBytes + SessionLog::kChunkBytes) {
    return fail("spazio insufficiente");
  }
  if (!gImu.configure(hz)) {
    return fail("IMU non configurata");
  }
  if (!sessionLog.start(hz, gImu.whoAmI(), gImu.gyroBandwidthHz(), gImu.accelBandwidthHz())) {
    gImu.configure(gOdrHz);
    return fail("file non creato");
  }
  if (!gImu.startFifo()) {
    sessionLog.stop();
    sessionLog.removeFile();
    gImu.configure(gOdrHz);
    return fail("FIFO non avviata");
  }
  gOdrHz = hz;
  gStopForSpace = false;
  gRingFull = false;
  gLogging = true;
  armTimer(hz);
  gLastReportMs = millis();
  Serial.print("start ");
  Serial.print(hz);
  Serial.println(" Hz");
  return true;
}

void reportProgress() {
  if (!gLogging || millis() - gLastReportMs < 5000) {
    return;
  }
  gLastReportMs = millis();
  Serial.print("samples=");
  Serial.print(sessionLog.sampleCount());
  Serial.print(" overflow=");
  Serial.println(sessionLog.overflowCount());
}

void noteWifiStatus() {
  if (!gApUp) {
    return;
  }
  const int status = WiFi.status();
  static int last = -1;
  if (status == last) {
    return;
  }
  last = status;
  Serial.print("wifi ");
  Serial.print(millis());
  Serial.print(" ");
  if (status == WL_AP_CONNECTED) {
    Serial.println("telefono associato");
  } else if (status == WL_AP_LISTENING) {
    Serial.println("in ascolto");
  } else {
    Serial.println(status);
  }
}

void logPulse() {
  static uint32_t last = 0;
  const uint32_t now = millis();
  if (now - last < 2000) {
    return;
  }
  last = now;
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  Serial.print("tick status=");
  Serial.print(gApUp ? WiFi.status() : -1);
  Serial.print(" ip=");
  Serial.print(gApUp ? WiFi.localIP() : IPAddress());
  if (sessionLog.space(&freeBytes, &totalBytes)) {
    Serial.print(" liberi=");
    Serial.print(static_cast<unsigned long>(freeBytes));
    Serial.print(" totale=");
    Serial.println(static_cast<unsigned long>(totalBytes));
  } else {
    Serial.println(" spazio no");
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  Serial.println("IceSense logger, core M7");

  if (gImu.begin()) {
    Serial.print("WHO_AM_I=0x");
    Serial.print(gImu.whoAmI(), HEX);
    Serial.print(" addr=0x");
    Serial.println(gImu.address(), HEX);
  } else {
    Serial.println("WHO_AM_I assente");
  }

  if (!sessionLog.mount()) {
    Serial.println(sessionLog.mountError());
  }

  WiFi.config(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
              IPAddress(255, 255, 255, 0));
  const int ap = WiFi.beginAP(kSsid, kPassword);
  gApUp = ap == WL_AP_LISTENING;
  if (gApUp) {
    httpSetHooks(startSession, stopSession);
    httpBegin();
    Serial.print("AP ");
    Serial.print(kSsid);
    Serial.print(" ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.print("AP non avviato, codice ");
    Serial.println(ap);
  }
}

void loop() {
  if (gFifoDue) {
    gFifoDue = false;
    if (gLogging) {
      drainFifo();
    }
  }
  if (!gLogging) {
    refreshPreview();
  }
  if (gLogging && (gStopForSpace || gRingFull)) {
    Serial.println(gRingFull ? "stop anello pieno" : "stop disco pieno");
    stopSession();
  }

  bool served = false;
  if (gApUp) {
    HttpSnapshot snapshot = {};
    fillSnapshot(snapshot);
    served = httpPoll(snapshot);
  }
  reportProgress();
  noteWifiStatus();
  logPulse();

  // WFI leaves this thread runnable, so the DHCP thread never runs and the
  // phone associates but cannot get an address. A short RTOS sleep yields.
  if (!served && !gFifoDue) {
    rtos::ThisThread::sleep_for(std::chrono::milliseconds(5));
  }
}
