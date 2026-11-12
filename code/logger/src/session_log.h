#pragma once

#include <Arduino.h>
#include <stdint.h>

// Download layout of session.bin. Little-endian, 64-byte header,
// then packed int16 samples ax, ay, az, gx, gy, gz. Temperature is not stored.
// On flash the first 64 bytes stay zero. Stop writes /user/session.hdr and the
// read path copies it over the download. Rewriting byte 0 of the log copies
// every LittleFS block and holds Stop for minutes.
// Offsets: magic 0, header_bytes 8, sample_bytes 10, odr 12, gyro_fs 14,
// accel_fs 16, gyro_bw 18, accel_bw 20, whoami 22, clean_stop 23, t0_ms 24,
// sample_count 28, overflow_count 32, hole_index[4] 36, reserved 52.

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

class SessionLog {
 public:
  static constexpr size_t kChunkBytes = 1008;  // 84 samples, just under 1 KB
  static constexpr uint32_t kMinFreeBytes = 64 * 1024;
  static constexpr const char* kPath = "/user/session.bin";

  bool mount();
  bool mounted() const { return mounted_; }
  const char* mountError() const { return mountError_; }

  bool space(uint64_t* freeBytes, uint64_t* totalBytes);
  bool fileExists() const;
  uint32_t fileSize() const;
  // Prints every name in /user and the real byte size. Used to check the page.
  void logContents() const;

  bool start(uint16_t odrHz, uint8_t whoami, uint16_t gyroBwHz, uint16_t accelBwHz);
  bool active() const { return file_ != nullptr; }
  uint32_t sampleCount() const { return header_.sample_count; }
  uint32_t overflowCount() const { return header_.overflow_count; }
  // Live counters while recording, otherwise the committed header.
  bool storedCounts(uint32_t* samples, uint32_t* overflow) const;
  uint16_t odrHz() const { return header_.odr_hz; }

  // Copies one sample into the RAM ring. Returns false if the ring is full.
  bool pushSample(const int16_t sample[6]);
  void noteOverflow();
  // Writes one chunk when the ring holds 1 KB, or everything on force.
  bool flush(bool force);
  void stop();
  bool removeFile();
  // session.bin keeps a blank header. This paints the real ICESLOG1 record
  // over a download chunk so Stop does not rewrite the log.
  void patchRead(uint8_t* dest, uint32_t offset, uint32_t length) const;

  // Reads the closed file. The writer must be stopped.
  bool streamTo(bool (*writeFn)(const uint8_t* data, size_t length, void* context), void* context);

 private:
  bool commitHeader();
  bool loadCommittedHeader(IcesHeader* out) const;
  bool readSidecar(IcesHeader* out) const;
  void fillHeader(uint16_t odrHz, uint8_t whoami, uint16_t gyroBwHz, uint16_t accelBwHz);

  bool mounted_ = false;
  bool headerCommitted_ = false;
  char mountError_[96] = "flash not mounted";
  FILE* file_ = nullptr;
  IcesHeader header_ = {};
  // Holds about two seconds at 1000 Hz. Appends only; the header is a
  // separate small file written on stop.
  uint8_t ioBuf_[32768] = {};
  uint32_t lastSyncMs_ = 0;
  // 96 KB is about eight seconds at 1000 Hz (12 bytes per sample). The
  // fast thread fills this while a flash erase occupies the slow thread.
  uint8_t ring_[96 * 1024];
  size_t ringHead_ = 0;
  size_t ringCount_ = 0;
  uint32_t lastFlushMs_ = 0;
};

extern SessionLog sessionLog;
