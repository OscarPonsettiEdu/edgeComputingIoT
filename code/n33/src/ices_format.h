#pragma once

#include <stdint.h>

// Same 64-byte ICESLOG1 header as code/h7/src/session_log.h.
// Samples that follow are little-endian int16 ax, ay, az, gx, gy, gz.

struct __attribute__((packed)) IcesHeader {
  char magic[8];
  uint16_t header_bytes;
  uint16_t sample_bytes;
  uint16_t odr_hz;
  uint16_t gyro_fs_dps;
  uint16_t accel_fs_g;
  uint16_t gyro_bw_hz;
  uint16_t accel_bw_hz;
  uint8_t whoami;
  uint8_t clean_stop;
  uint32_t t0_ms;
  uint32_t sample_count;
  uint32_t overflow_count;
  uint32_t hole_index[4];
  uint8_t reserved[12];
};

static_assert(sizeof(IcesHeader) == 64, "ICESLOG1 header must stay 64 bytes");

// USB frames, both directions: 0xA5 0x5A, type, uint16le length, payload.
constexpr uint8_t kUsbMagic0 = 0xA5;
constexpr uint8_t kUsbMagic1 = 0x5A;

constexpr uint8_t kFrameStatus = 1;
constexpr uint8_t kFramePreview = 2;
constexpr uint8_t kFrameSamples = 3;
constexpr uint8_t kFrameHeader = 4;
constexpr uint8_t kFrameTrailer = 5;
constexpr uint8_t kFrameNak = 6;

constexpr uint8_t kCmdStart = 1;
constexpr uint8_t kCmdStop = 2;
constexpr uint8_t kCmdClear = 3;
