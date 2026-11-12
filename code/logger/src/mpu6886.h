#pragma once

#include <Arduino.h>
#include <stdint.h>

// MPU-6886 on Wire (D11 SDA / PH8, D12 SCL / PH7). Six axes only:
// the chip has no magnetometer. FIFO frames are 14 bytes
// (accel, temperature, gyro); temperature is discarded.
class Mpu6886 {
 public:
  static constexpr uint8_t kWhoAmI = 0x19;
  static constexpr float kAccelLsbPerG = 2048.0f;    // ±16 g
  static constexpr float kGyroLsbPerDps = 16.384f;   // ±2000 dps

  bool begin();
  bool configure(uint16_t odrHz);
  bool startFifo();
  void stopFifo();

  // Pull every complete 14-byte FIFO frame. Temperature bytes are dropped.
  // overflow is set when FIFO_OFLOW_INT was latched (the read clears it).
  using SampleHandler = void (*)(const int16_t sample[6], void* context);
  int drain(SampleHandler handler, void* context, bool* overflow);

  // Direct register read for the live preview while the FIFO is off.
  bool readLatest();

  uint8_t address() const { return address_; }
  uint8_t whoAmI() const { return whoami_; }
  uint16_t odrHz() const { return odrHz_; }
  uint16_t gyroBandwidthHz() const { return gyroBw_; }
  uint16_t accelBandwidthHz() const { return accelBw_; }
  bool ok() const { return whoami_ == kWhoAmI; }

  void latest(float& ax, float& ay, float& az, float& gx, float& gy, float& gz) const;
  void setLatestRaw(const int16_t sample[6]);

  // Stand-in for the chip when it is not wired. The 1024-byte FIFO is filled
  // from the clock at odrHz. A frame that does not fit is dropped, and each
  // drain waits for the 400 kHz I2C transfer the real read would spend.
  bool startSimulatedFifo(uint16_t odrHz);
  void stopSimulatedFifo();
  void endSimulatedFifo();
  bool fifoSimulated() const { return simRunning_; }

  static bool supportedRate(uint16_t odrHz);
  static uint32_t timerPeriodUs(uint16_t odrHz);
  // Filter bandwidths of a supported rate, without touching the chip.
  static bool bandwidthFor(uint16_t odrHz, uint16_t& gyroBwHz, uint16_t& accelBwHz);

 private:
  bool writeReg(uint8_t reg, uint8_t value);
  bool readRegs(uint8_t reg, uint8_t* dest, uint8_t length);
  bool probe(uint8_t address);

  uint8_t address_ = 0x68;
  uint8_t whoami_ = 0;
  uint16_t odrHz_ = 1000;
  uint16_t gyroBw_ = 176;
  uint16_t accelBw_ = 420;
  uint8_t gyroDlpf_ = 1;
  uint8_t accelDlpf_ = 7;
  uint8_t sampleDiv_ = 0;
  int16_t last_[6] = {0, 0, 0, 0, 0, 0};
  volatile bool simRunning_ = false;
};
