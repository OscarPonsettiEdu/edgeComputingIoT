#include "lsm6ds3.h"

#include <Wire.h>
#include <string.h>

namespace {

constexpr uint8_t kAddr = 0x6A;
constexpr uint8_t kWhoReg = 0x0F;
constexpr uint8_t kCtrl1Xl = 0x10;
constexpr uint8_t kCtrl2G = 0x11;
constexpr uint8_t kCtrl3C = 0x12;
constexpr uint8_t kCtrl4C = 0x13;
constexpr uint8_t kCtrl6C = 0x15;
constexpr uint8_t kCtrl7G = 0x16;
constexpr uint8_t kCtrl8Xl = 0x17;
constexpr uint8_t kOutXLG = 0x22;
constexpr uint8_t kFifoCtrl2 = 0x07;
constexpr uint8_t kFifoCtrl3 = 0x08;
constexpr uint8_t kFifoCtrl4 = 0x09;
constexpr uint8_t kFifoCtrl5 = 0x0A;
constexpr uint8_t kFifoStatus1 = 0x3A;
constexpr uint8_t kFifoData = 0x3E;

constexpr uint8_t kBdu = 0x44;          // BDU | IF_INC
constexpr uint8_t kFsAccel16g = 0x04;   // FS_XL = 01
constexpr uint8_t kFsGyro2000 = 0x0C;   // FS_G = 11
constexpr uint8_t kFifoBoth = 0x09;     // gyro and accel, no decimation
constexpr uint8_t kFifoOverRun = 0x40;

int16_t decodeLe(uint8_t lo, uint8_t hi) {
  return static_cast<int16_t>((static_cast<uint16_t>(hi) << 8) | lo);
}

}  // namespace

const Lsm6ds3::Preset* Lsm6ds3::findPreset(uint16_t odrHz) {
  static constexpr Preset kPresets[] = {
      {833, 0x07, 400, 416, 200},
      {416, 0x06, 200, 208, 500},
      {208, 0x05, 100, 104, 1600},
      {104, 0x04, 50, 52, 3200},
  };
  for (const Preset& preset : kPresets) {
    if (preset.odrHz == odrHz) {
      return &preset;
    }
  }
  return nullptr;
}

bool Lsm6ds3::supportedRate(uint16_t odrHz) { return findPreset(odrHz) != nullptr; }

uint32_t Lsm6ds3::timerPeriodMs(uint16_t odrHz) {
  const Preset* preset = findPreset(odrHz);
  return preset == nullptr ? 500 : preset->periodMs;
}

bool Lsm6ds3::writeReg(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(kAddr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool Lsm6ds3::readRegs(uint8_t reg, uint8_t* dest, size_t length) {
  Wire.beginTransmission(kAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  const size_t got = Wire.requestFrom(static_cast<uint8_t>(kAddr), length);
  if (got != length) {
    return false;
  }
  for (size_t i = 0; i < length; ++i) {
    dest[i] = static_cast<uint8_t>(Wire.read());
  }
  return true;
}

bool Lsm6ds3::readFifoBytes(uint8_t* dest, size_t length) {
  // A burst from FIFO_DATA_OUT_L stays on the FIFO pair.
  return readRegs(kFifoData, dest, length);
}

bool Lsm6ds3::discardWords(uint16_t words) {
  uint8_t junk[32];
  while (words > 0) {
    const uint16_t step = words > 16 ? 16 : words;
    if (!readFifoBytes(junk, static_cast<size_t>(step) * 2)) {
      return false;
    }
    words = static_cast<uint16_t>(words - step);
  }
  return true;
}

void Lsm6ds3::remember(const int16_t sample[6]) {
  for (int i = 0; i < 6; ++i) {
    last_[i] = sample[i];
  }
}

void Lsm6ds3::latest(int16_t sample[6]) const {
  for (int i = 0; i < 6; ++i) {
    sample[i] = last_[i];
  }
}

void Lsm6ds3::resetFifo() {
  const uint8_t odr = static_cast<uint8_t>(odrNibble_ << 3);
  writeReg(kFifoCtrl5, odr);  // bypass, which clears the FIFO
  delay(1);
  writeReg(kFifoCtrl5, static_cast<uint8_t>(odr | 0x01));  // stop when full
  discardNext_ = true;
}

bool Lsm6ds3::begin() {
  Wire.begin();
  Wire.setClock(400000);
  delay(20);
  uint8_t id = 0;
  if (!readRegs(kWhoReg, &id, 1)) {
    whoami_ = 0;
    return false;
  }
  whoami_ = id;
  if (id != kWhoAmI) {
    return false;
  }
  return configure(416);
}

bool Lsm6ds3::configure(uint16_t odrHz) {
  const Preset* preset = findPreset(odrHz);
  if (preset == nullptr || whoami_ != kWhoAmI) {
    return false;
  }
  stopFifo();
  if (!writeReg(kCtrl3C, 0x01)) {
    return false;
  }
  for (int i = 0; i < 30; ++i) {
    uint8_t ctrl3 = 0xFF;
    if (readRegs(kCtrl3C, &ctrl3, 1) && (ctrl3 & 0x01) == 0) {
      break;
    }
    delay(1);
  }
  const uint8_t odr = static_cast<uint8_t>(preset->odrNibble << 4);
  if (!writeReg(kCtrl3C, kBdu) || !writeReg(kCtrl1Xl, static_cast<uint8_t>(odr | kFsAccel16g)) ||
      !writeReg(kCtrl2G, static_cast<uint8_t>(odr | kFsGyro2000)) || !writeReg(kCtrl4C, 0x00) ||
      !writeReg(kCtrl6C, 0x00) || !writeReg(kCtrl7G, 0x00) || !writeReg(kCtrl8Xl, 0x00) ||
      !writeReg(kFifoCtrl2, 0x00) || !writeReg(kFifoCtrl3, kFifoBoth) ||
      !writeReg(kFifoCtrl4, 0x00)) {
    return false;
  }
  odrHz_ = preset->odrHz;
  odrNibble_ = preset->odrNibble;
  gyroBw_ = preset->gyroBw;
  accelBw_ = preset->accelBw;
  periodMs_ = preset->periodMs;
  return readLatest();
}

bool Lsm6ds3::startFifo() {
  if (!ok()) {
    return false;
  }
  resetFifo();
  return true;
}

void Lsm6ds3::stopFifo() {
  writeReg(kFifoCtrl5, static_cast<uint8_t>(odrNibble_ << 3));
  discardNext_ = false;
}

int Lsm6ds3::drain(SampleHandler handler, void* context, bool* overflow) {
  if (overflow != nullptr) {
    *overflow = false;
  }
  uint8_t status[4] = {};
  if (!readRegs(kFifoStatus1, status, 4)) {
    return 0;
  }
  uint16_t words = static_cast<uint16_t>(status[0] | ((status[1] & 0x0F) << 8));
  const bool overrun = (status[1] & kFifoOverRun) != 0;
  const uint16_t pattern = static_cast<uint16_t>(status[2] | ((status[3] & 0x03) << 8));
  if ((overrun || (pattern > 0 && pattern < 6)) && overflow != nullptr) {
    *overflow = true;
  }
  if (pattern > 0 && pattern < 6 && pattern <= words) {
    const uint16_t skip = static_cast<uint16_t>(6 - pattern);
    if (skip <= words && discardWords(skip)) {
      words = static_cast<uint16_t>(words - skip);
    }
  } else if (pattern >= 6) {
    resetFifo();
    if (overflow != nullptr) {
      *overflow = true;
    }
    return 0;
  }

  int popped = 0;
  uint8_t block[120];
  while (words >= 6) {
    const uint16_t samples = words / 6;
    const uint16_t batch = samples > 10 ? 10 : samples;
    const size_t nbytes = static_cast<size_t>(batch) * 12;
    if (!readFifoBytes(block, nbytes)) {
      break;
    }
    for (uint16_t i = 0; i < batch; ++i) {
      const uint8_t* frame = block + static_cast<size_t>(i) * 12;
      const int16_t gx = decodeLe(frame[0], frame[1]);
      const int16_t gy = decodeLe(frame[2], frame[3]);
      const int16_t gz = decodeLe(frame[4], frame[5]);
      const int16_t ax = decodeLe(frame[6], frame[7]);
      const int16_t ay = decodeLe(frame[8], frame[9]);
      const int16_t az = decodeLe(frame[10], frame[11]);
      int16_t sample[6] = {ax, ay, az, gx, gy, gz};
      if (discardNext_) {
        discardNext_ = false;
        continue;
      }
      remember(sample);
      if (handler != nullptr) {
        handler(sample, context);
      }
      ++popped;
    }
    words = static_cast<uint16_t>(words - batch * 6);
  }
  if (overrun) {
    resetFifo();
  }
  return popped;
}

bool Lsm6ds3::readLatest() {
  if (!ok()) {
    return false;
  }
  uint8_t frame[12];
  if (!readRegs(kOutXLG, frame, sizeof(frame))) {
    return false;
  }
  int16_t sample[6] = {decodeLe(frame[6], frame[7]),  decodeLe(frame[8], frame[9]),
                       decodeLe(frame[10], frame[11]), decodeLe(frame[0], frame[1]),
                       decodeLe(frame[2], frame[3]),   decodeLe(frame[4], frame[5])};
  remember(sample);
  return true;
}
