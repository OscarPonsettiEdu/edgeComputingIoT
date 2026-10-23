#pragma once

#include <Arduino.h>
#include <stdint.h>

// Onboard LSM6DS3 on Wire (A4 SDA, A5 SCL), address 0x6A.
// INT1 and INT2 are not wired to the SAMD21. FIFO is polled.
class Lsm6ds3 {
 public:
  static constexpr uint8_t kWhoAmI = 0x69;
  static constexpr float kAccelLsbPerG = 2048.0f;  // ±16 g
  static constexpr float kGyroMdpsPerLsb = 70.0f;  // ±2000 dps

  bool begin();
  bool configure(uint16_t odrHz);
  bool startFifo();
  void stopFifo();

  using SampleHandler = void (*)(const int16_t sample[6], void* context);
  // Reads every aligned gyro+accel frame. Temperature is not in the FIFO.
  // overflow is set when the FIFO stopped full or the pattern had to be resynced.
  int drain(SampleHandler handler, void* context, bool* overflow);

  bool readLatest();

  uint8_t whoAmI() const { return whoami_; }
  uint16_t odrHz() const { return odrHz_; }
  uint16_t gyroBandwidthHz() const { return gyroBw_; }
  uint16_t accelBandwidthHz() const { return accelBw_; }
  bool ok() const { return whoami_ == kWhoAmI; }
  uint32_t periodMs() const { return periodMs_; }

  void latest(int16_t sample[6]) const;

  static bool supportedRate(uint16_t odrHz);
  static uint32_t timerPeriodMs(uint16_t odrHz);

 private:
  bool writeReg(uint8_t reg, uint8_t value);
  bool readRegs(uint8_t reg, uint8_t* dest, size_t length);
  bool readFifoBytes(uint8_t* dest, size_t length);
  bool discardWords(uint16_t words);
  void resetFifo();
  void remember(const int16_t sample[6]);

  uint8_t whoami_ = 0;
  uint16_t odrHz_ = 416;
  uint16_t gyroBw_ = 208;
  uint16_t accelBw_ = 200;
  uint32_t periodMs_ = 500;
  uint8_t odrNibble_ = 0x06;
  bool discardNext_ = false;
  int16_t last_[6] = {};

  struct Preset {
    uint16_t odrHz;
    uint8_t odrNibble;
    uint16_t accelBw;
    uint16_t gyroBw;
    uint32_t periodMs;
  };
  static const Preset* findPreset(uint16_t odrHz);
};
