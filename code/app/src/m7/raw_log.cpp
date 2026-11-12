#include "raw_log.h"

#include <cstring>
#include <stdio.h>

#include "shared.h"

namespace {

constexpr const char* kPath = "/user/session.bin";
constexpr const char* kHeaderPath = "/user/session.hdr";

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

static_assert(sizeof(IcesHeader) == 64, "ICESLOG1 header is 64 bytes");

FILE* gFile = nullptr;
uint32_t gSamples = 0;
uint32_t gBytes = 0;

int16_t code(float value, float lsb) {
  int coded = static_cast<int>(value * lsb);
  if (coded > 32767) {
    coded = 32767;
  }
  if (coded < -32768) {
    coded = -32768;
  }
  return static_cast<int16_t>(coded);
}

}  // namespace

void rawBegin() {
  if (!kRawLog) {
    return;
  }
  gSamples = 0;
  gBytes = 0;
  gFile = fopen(kPath, "wb");
  if (gFile == nullptr) {
    return;
  }
  uint8_t blank[64] = {};
  fwrite(blank, 1, sizeof(blank), gFile);
}

void rawWrite(const icesense::Sample& sample) {
  if (!kRawLog || gFile == nullptr) {
    return;
  }
  int16_t frame[6] = {code(sample.ax, 2048.f),     code(sample.ay, 2048.f),
                      code(sample.az, 2048.f),     code(sample.gx, 16.384f),
                      code(sample.gy, 16.384f),    code(sample.gz, 16.384f)};
  fwrite(frame, sizeof(frame), 1, gFile);
  ++gSamples;
}

void rawEnd(uint32_t samples, uint32_t overflow) {
  if (!kRawLog) {
    return;
  }
  if (gFile != nullptr) {
    fclose(gFile);
    gFile = nullptr;
  }
  IcesHeader header = {};
  memcpy(header.magic, "ICESLOG1", 8);
  header.header_bytes = 64;
  header.sample_bytes = 12;
  header.odr_hz = 500;
  header.gyro_fs_dps = 2000;
  header.accel_fs_g = 16;
  header.gyro_bw_hz = 176;
  header.accel_bw_hz = 218;
  header.clean_stop = 1;
  header.sample_count = samples == 0 ? gSamples : samples;
  header.overflow_count = overflow;
  gBytes = 64u + header.sample_count * 12u;
  for (int i = 0; i < 4; ++i) {
    header.hole_index[i] = 0xFFFFFFFFu;
  }
  FILE* sidecar = fopen(kHeaderPath, "wb");
  if (sidecar != nullptr) {
    fwrite(&header, sizeof(header), 1, sidecar);
    fclose(sidecar);
  }
}

void rawNoteSize() {
  if (!kRawLog) {
    return;
  }
  FILE* file = fopen(kPath, "rb");
  if (file == nullptr) {
    return;
  }
  if (fseek(file, 0, SEEK_END) == 0) {
    const long size = ftell(file);
    if (size > 0) {
      gBytes = static_cast<uint32_t>(size);
    }
  }
  fclose(file);
}

uint32_t rawBytes() { return kRawLog ? gBytes : 0; }

bool rawRead(uint32_t offset, uint8_t* dest, uint32_t length, uint32_t* got) {
  *got = 0;
  if (!kRawLog) {
    return false;
  }
  if (offset < 64) {
    FILE* sidecar = fopen(kHeaderPath, "rb");
    if (sidecar == nullptr) {
      return false;
    }
    uint8_t header[64];
    const bool ok = fread(header, 1, 64, sidecar) == 64;
    fclose(sidecar);
    if (!ok) {
      return false;
    }
    const uint32_t n = length < 64 - offset ? length : 64 - offset;
    memcpy(dest, header + offset, n);
    *got = n;
    return true;
  }
  FILE* file = fopen(kPath, "rb");
  if (file == nullptr) {
    return false;
  }
  if (fseek(file, static_cast<long>(offset), SEEK_SET) != 0) {
    fclose(file);
    return false;
  }
  *got = static_cast<uint32_t>(fread(dest, 1, length, file));
  fclose(file);
  return true;
}
