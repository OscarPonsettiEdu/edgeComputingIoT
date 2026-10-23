#include "mpu6886.h"

#include <Wire.h>

namespace {

constexpr uint8_t kRegSmpDiv = 0x19;
constexpr uint8_t kRegConfig = 0x1A;
constexpr uint8_t kRegGyroConfig = 0x1B;
constexpr uint8_t kRegAccelConfig = 0x1C;
constexpr uint8_t kRegAccelConfig2 = 0x1D;
constexpr uint8_t kRegFifoEn = 0x23;
constexpr uint8_t kRegIntStatus = 0x3A;
constexpr uint8_t kRegAccelXoutH = 0x3B;
constexpr uint8_t kRegUserCtrl = 0x6A;
constexpr uint8_t kRegPwrMgmt1 = 0x6B;
constexpr uint8_t kRegFifoCountH = 0x72;
constexpr uint8_t kRegFifoRw = 0x74;
constexpr uint8_t kRegWhoAmI = 0x75;

constexpr uint8_t kFifoEnGyroAccel = 0x18;  // GYRO_FIFO_EN | ACCEL_FIFO_EN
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
  if (!writeReg(kRegFifoEn, kFifoEnGyroAccel)) {
    return false;
  }
  return writeReg(kRegUserCtrl, kUserFifoEn);
}

void Mpu6886::stopFifo() {
  writeReg(kRegFifoEn, 0x00);
  writeReg(kRegUserCtrl, kUserFifoRst);
}

int Mpu6886::drain(SampleHandler handler, void* context, bool* overflow) {
  if (overflow != nullptr) {
    *overflow = false;
  }
  uint8_t countBytes[2] = {0, 0};
  if (!readRegs(kRegFifoCountH, countBytes, 2)) {
    return 0;
  }
  uint16_t count = (static_cast<uint16_t>(countBytes[0]) << 8) | countBytes[1];
  if (count > 1024) {
    count = static_cast<uint16_t>(count & 0x03FF);
  }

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
