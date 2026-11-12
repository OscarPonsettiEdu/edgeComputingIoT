#include "mpu6886.h"

#include <Wire.h>
#include <mbed.h>

namespace {

constexpr uint8_t kRegSmpDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelConfig2 = 0x1D;
constexpr uint8_t kRegFifoEn = 0x23;
constexpr uint8_t kRegIntEnable = 0x38;
constexpr uint8_t kRegIntStatus = 0x3A;
constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegUserCtrl = 0x6A;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegFifoCountH = 0x72;
constexpr uint8_t kRegFifoRw = 0x74;
constexpr uint8_t kRegWhoAmI = 0x75;

// TEMP + gyro X/Y/Z + accel. That is the 14-byte frame drain() decodes.
// 0x18 would be Z gyro and accel only, and the samples would come apart.
constexpr uint8_t kFifoEnGyroAccel = 0xF8;
constexpr uint8_t kIntEnableFifoOflow = 0x10;
constexpr uint8_t kUserFifoEn = 0x40;
constexpr uint8_t kUserFifoRst = 0x04;
constexpr uint8_t kFifoOverflow = 0x10;
constexpr uint8_t kClkSelGyroX = 0x01;

struct RatePreset {
  uint16_t odrHz;
  uint8_t sampleDiv;
  uint8_t gyroDlpf;
  uint16_t gyroBw;
  uint8_t accelDlpf;
  uint16_t accelBw;
};

// Widest digital filter whose noise bandwidth stays under Nyquist,
// except 1000 Hz where the accel filter is the widest 1 kHz-path setting.
constexpr RatePreset kPresets[] = {
    {1000, 0, 1, 176, 7, 420},
    {500, 1, 1, 176, 1, 218},
    {250, 3, 2, 92, 2, 99},
    {100, 9, 3, 41, 3, 45},
};

const RatePreset* findPreset(uint16_t odrHz) {
  for (const RatePreset& preset : kPresets) {
    if (preset.odrHz == odrHz) {
      return &preset;
    }
  }
  return nullptr;
}

int16_t decodeBe(uint8_t hi, uint8_t lo) {
  return static_cast<int16_t>((static_cast<uint16_t>(hi) << 8) | lo);
}

}  // namespace

bool Mpu6886::supportedRate(uint16_t odrHz) { return findPreset(odrHz) != nullptr; }

bool Mpu6886::bandwidthFor(uint16_t odrHz, uint16_t& gyroBwHz, uint16_t& accelBwHz) {
  const RatePreset* preset = findPreset(odrHz);
  if (preset == nullptr) {
    return false;
  }
  gyroBwHz = preset->gyroBw;
  accelBwHz = preset->accelBw;
  return true;
}

uint32_t Mpu6886::timerPeriodUs(uint16_t odrHz) {
  // 50 ms at 500 Hz and 20 ms at 1000 Hz are the plan's explicit periods.
  // Other rates wake at half the FIFO fill time (1024 / 14 frames).
  if (odrHz == 1000) {
    return 20000;
  }
  if (odrHz == 500) {
    return 50000;
  }
  const float frames = 1024.0f / 14.0f;
  const float halfSeconds = frames / static_cast<float>(odrHz) * 0.5f;
  return static_cast<uint32_t>(halfSeconds * 1000000.0f);
}

bool Mpu6886::writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address_);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool Mpu6886::readRegs(uint8_t reg, uint8_t* dest, uint8_t length) {
  Wire.beginTransmission(address_);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(address_, length) != length) {
    return false;
  }
  for (uint8_t i = 0; i < length; ++i) {
    dest[i] = static_cast<uint8_t>(Wire.read());
  }
  return true;
}

bool Mpu6886::probe(uint8_t address) {
  address_ = address;
  uint8_t id = 0;
  if (!readRegs(kRegWhoAmI, &id, 1)) {
    return false;
  }
  whoami_ = id;
  return id == kWhoAmI;
}

bool Mpu6886::begin() {
  // Wire is built on I2C_SDA/I2C_SCL. On the Portenta map those are D11 (PH8)
  // and D12 (PH7), the Grove socket.
  static_assert(PIN_WIRE_SDA == D11, "MPU-6886 SDA is D11");
  static_assert(PIN_WIRE_SCL == D12, "MPU-6886 SCL is D12");
  Wire.begin();
  Wire.setClock(400000);
  delay(20);
  if (!probe(0x68) && !probe(0x69)) {
    whoami_ = 0;
    return false;
  }
  return configure(1000);
}

bool Mpu6886::configure(uint16_t odrHz) {
  const RatePreset* preset = findPreset(odrHz);
  if (preset == nullptr || !ok()) {
    return false;
  }

  stopFifo();
  // Wake, then clock from the gyro PLL. Bit 7 of CONFIG stays 0.
  if (!writeReg(kRegPwrMgmt1, 0x80)) {
    return false;
  }
  delay(100);
  if (!writeReg(kRegPwrMgmt1, kClkSelGyroX)) {
    return false;
  }
  delay(50);

  const uint8_t config = static_cast<uint8_t>(0x40 | preset->gyroDlpf);  // FIFO_MODE=1
  if (!writeReg(kRegConfig, config) || !writeReg(kRegGyroConfig, 0x18) ||
      !writeReg(kRegAccelConfig, 0x18) || !writeReg(kRegAccelConfig2, preset->accelDlpf) ||
      !writeReg(kRegSmpDiv, preset->sampleDiv)) {
    return false;
  }

  odrHz_ = preset->odrHz;
  gyroBw_ = preset->gyroBw;
  accelBw_ = preset->accelBw;
  gyroDlpf_ = preset->gyroDlpf;
  accelDlpf_ = preset->accelDlpf;
  sampleDiv_ = preset->sampleDiv;
  return readLatest();
}

bool Mpu6886::startFifo() {
  if (!ok()) {
    return false;
  }
  if (!writeReg(kRegUserCtrl, kUserFifoRst)) {
    return false;
  }
  delay(10);
  if (!writeReg(kRegIntEnable, kIntEnableFifoOflow) || !writeReg(kRegFifoEn, kFifoEnGyroAccel)) {
    return false;
  }
  return writeReg(kRegUserCtrl, kUserFifoEn);
}

void Mpu6886::stopFifo() {
  writeReg(kRegFifoEn, 0x00);
  writeReg(kRegUserCtrl, kUserFifoRst);
}

namespace {

// MPU-6886 FIFO: 1024 bytes. Accel + temperature + gyro is one 14-byte frame.
// CONFIG FIFO_MODE = 1, so a frame that does not fit is dropped and the
// overflow flag stays set until the status read.
constexpr uint16_t kSimFifoBytes = 1024;
constexpr uint16_t kSimFrameBytes = 14;

struct SimFifo {
  uint8_t data[kSimFifoBytes];
  uint16_t head;
  uint16_t tail;
  uint16_t count;
  bool overflow;
  volatile bool running;
  uint32_t seq;
  uint32_t lastUs;
  uint16_t odrHz;
};

SimFifo gSim;

void storeBe(uint8_t* dest, int16_t value) {
  const uint16_t bits = static_cast<uint16_t>(value);
  dest[0] = static_cast<uint8_t>(bits >> 8);
  dest[1] = static_cast<uint8_t>(bits);
}

void onSimSample() {
  if (!gSim.running) {
    return;
  }
  const uint32_t n = gSim.seq++;
  uint8_t frame[kSimFrameBytes] = {};
  storeBe(frame + 0, 0);
  storeBe(frame + 2, static_cast<int16_t>((n % 200) - 100));
  storeBe(frame + 4, 2048);
  const int32_t gx = (static_cast<int32_t>((n / 10) % 400) - 200) * 30;
  storeBe(frame + 8, static_cast<int16_t>(gx));
  storeBe(frame + 10, (n / 200) % 2 == 0 ? 164 : -164);
  storeBe(frame + 12, 0);

  mbed::CriticalSectionLock lock;
  if (!gSim.running) {
    return;
  }
  if (static_cast<uint16_t>(gSim.count + kSimFrameBytes) > kSimFifoBytes) {
    gSim.overflow = true;
    return;
  }
  for (uint16_t i = 0; i < kSimFrameBytes; ++i) {
    gSim.data[gSim.head] = frame[i];
    gSim.head = static_cast<uint16_t>((gSim.head + 1) % kSimFifoBytes);
  }
  gSim.count = static_cast<uint16_t>(gSim.count + kSimFrameBytes);
}

// One I2C register read at 400 kHz: address, register, restart, address, data.
uint32_t i2cReadUs(uint16_t dataBytes) {
  constexpr uint32_t kBusHz = 400000;
  const uint32_t clocks = (3u + dataBytes) * 9u;
  return (clocks * 1000000u + kBusHz - 1u) / kBusHz;
}

void catchUpSim() {
  if (!gSim.running || gSim.odrHz == 0) {
    return;
  }
  const uint32_t period = 1000000u / gSim.odrHz;
  const uint32_t now = micros();
  const uint32_t elapsed = now - gSim.lastUs;
  const uint32_t n = elapsed / period;
  if (n == 0) {
    return;
  }
  // FIFO_MODE=1: the clock does not wait. Frames that do not fit are gone
  // and their sequence numbers are skipped, so the log shows the hole.
  uint16_t room = 0;
  {
    mbed::CriticalSectionLock lock;
    room = static_cast<uint16_t>((kSimFifoBytes - gSim.count) / kSimFrameBytes);
  }
  const uint32_t keep = n < room ? n : room;
  gSim.lastUs += n * period;
  for (uint32_t i = 0; i < keep; ++i) {
    onSimSample();
  }
  if (n > keep) {
    mbed::CriticalSectionLock lock;
    gSim.seq += n - keep;
    gSim.overflow = true;
  }
}

int drainSimFifo(Mpu6886* imu, Mpu6886::SampleHandler handler, void* context, bool* overflow) {
  bool of = false;
  uint16_t count = 0;
  {
    mbed::CriticalSectionLock lock;
    of = gSim.overflow;
    gSim.overflow = false;
    count = gSim.count;
  }
  if (overflow != nullptr) {
    *overflow = of;
  }
  // Same shape as the real drain: one count read, one status read, then
  // one 14-byte transaction per frame. Samples keep arriving during that wait.
  const uint16_t frames = count / kSimFrameBytes;
  const uint32_t pauseUs =
      i2cReadUs(2) + i2cReadUs(1) + static_cast<uint32_t>(frames) * i2cReadUs(kSimFrameBytes);
  // The RTOS tick is 1 ms. Round the bus time up so the wait is never shorter
  // than the transfer, and so the flash thread can run while samples arrive.
  const uint32_t pauseMs = (pauseUs + 999u) / 1000u;
  if (pauseMs > 0) {
    rtos::ThisThread::sleep_for(pauseMs);
  }
  catchUpSim();

  int popped = 0;
  for (uint16_t n = 0; n < frames; ++n) {
    uint8_t frame[kSimFrameBytes];
    {
      mbed::CriticalSectionLock lock;
      if (gSim.count < kSimFrameBytes) {
        break;
      }
      for (uint16_t i = 0; i < kSimFrameBytes; ++i) {
        frame[i] = gSim.data[gSim.tail];
        gSim.tail = static_cast<uint16_t>((gSim.tail + 1) % kSimFifoBytes);
      }
      gSim.count = static_cast<uint16_t>(gSim.count - kSimFrameBytes);
    }
    int16_t sample[6] = {decodeBe(frame[0], frame[1]), decodeBe(frame[2], frame[3]),
                         decodeBe(frame[4], frame[5]), decodeBe(frame[8], frame[9]),
                         decodeBe(frame[10], frame[11]), decodeBe(frame[12], frame[13])};
    imu->setLatestRaw(sample);
    if (handler != nullptr) {
      handler(sample, context);
    }
    ++popped;
  }
  return popped;
}

}  // namespace

bool Mpu6886::startSimulatedFifo(uint16_t odrHz) {
  if (!supportedRate(odrHz) || odrHz == 0) {
    return false;
  }
  stopSimulatedFifo();
  gSim.head = 0;
  gSim.tail = 0;
  gSim.count = 0;
  gSim.overflow = false;
  gSim.seq = 0;
  gSim.odrHz = odrHz;
  gSim.lastUs = micros();
  gSim.running = true;
  simRunning_ = true;
  odrHz_ = odrHz;
  return true;
}

void Mpu6886::stopSimulatedFifo() {
  if (gSim.running) {
    catchUpSim();
  }
  gSim.running = false;
}

void Mpu6886::endSimulatedFifo() {
  stopSimulatedFifo();
  simRunning_ = false;
  gSim.count = 0;
  gSim.head = 0;
  gSim.tail = 0;
  gSim.overflow = false;
}

int Mpu6886::drain(SampleHandler handler, void* context, bool* overflow) {
  if (overflow != nullptr) {
    *overflow = false;
  }
  if (simRunning_) {
    catchUpSim();
    return drainSimFifo(this, handler, context, overflow);
  }
  uint8_t countBytes[2] = {0, 0};
  if (!readRegs(kRegFifoCountH, countBytes, 2)) {
    return 0;
  }
  uint16_t count = static_cast<uint16_t>(((static_cast<uint16_t>(countBytes[0]) << 8) | countBytes[1]) & 0x03FF);

  uint8_t status = 0;
  if (readRegs(kRegIntStatus, &status, 1) && (status & kFifoOverflow) && overflow != nullptr) {
    *overflow = true;
  }

  int popped = 0;
  while (count >= 14) {
    uint8_t frame[14];
    if (!readRegs(kRegFifoRw, frame, sizeof(frame))) {
      break;
    }
    int16_t sample[6] = {decodeBe(frame[0], frame[1]), decodeBe(frame[2], frame[3]),
                         decodeBe(frame[4], frame[5]), decodeBe(frame[8], frame[9]),
                         decodeBe(frame[10], frame[11]), decodeBe(frame[12], frame[13])};
    setLatestRaw(sample);
    if (handler != nullptr) {
      handler(sample, context);
    }
    count = static_cast<uint16_t>(count - 14);
    ++popped;
  }
  return popped;
}

bool Mpu6886::readLatest() {
  if (!ok()) {
    return false;
  }
  uint8_t frame[14];
  if (!readRegs(kRegAccelXoutH, frame, 14)) {
    return false;
  }
  int16_t sample[6] = {
      decodeBe(frame[0], frame[1]), decodeBe(frame[2], frame[3]), decodeBe(frame[4], frame[5]),
      decodeBe(frame[8], frame[9]), decodeBe(frame[10], frame[11]), decodeBe(frame[12], frame[13])};
  setLatestRaw(sample);
  return true;
}

void Mpu6886::setLatestRaw(const int16_t sample[6]) {
  for (int i = 0; i < 6; ++i) {
    last_[i] = sample[i];
  }
}

void Mpu6886::latest(float& ax, float& ay, float& az, float& gx, float& gy, float& gz) const {
  ax = static_cast<float>(last_[0]) / kAccelLsbPerG;
  ay = static_cast<float>(last_[1]) / kAccelLsbPerG;
  az = static_cast<float>(last_[2]) / kAccelLsbPerG;
  gx = static_cast<float>(last_[3]) / kGyroLsbPerDps;
  gy = static_cast<float>(last_[4]) / kGyroLsbPerDps;
  gz = static_cast<float>(last_[5]) / kGyroLsbPerDps;
}
