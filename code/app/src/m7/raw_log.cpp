#include "raw_log.h"

#include <Arduino.h>
#include <cstring>
#include <stdio.h>

#include "report_store.h"

namespace {

constexpr const char* kPath = "/user/session.bin";
constexpr const char* kHeaderPath = "/user/session.hdr";
constexpr uint32_t kHeaderBytes = 64;
constexpr uint32_t kSampleBytes = 12;
// Left free for the report: its summary is rewritten every 10 s and its
// events are appended, so the raw log must never fill the partition.
constexpr uint64_t kReserveBytes = 256 * 1024;
constexpr uint32_t kSyncMs = 2000;

// Same layout as code/logger/src/session_log.h. Offsets: magic 0,
// header_bytes 8, sample_bytes 10, odr 12, gyro_fs 14, accel_fs 16,
// gyro_bw 18, accel_bw 20, whoami 22, clean_stop 23, t0_ms 24,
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

static_assert(sizeof(IcesHeader) == kHeaderBytes, "ICESLOG1 header is 64 bytes");
static_assert(sizeof(RawSample) == kSampleBytes, "ICESLOG1 sample is 12 bytes");

FILE* gFile = nullptr;
IcesHeader gHeader = {};
// The stdio buffer of the open file. Static: 32 KB do not fit a thread stack.
uint8_t gIoBuf[kRawLog ? 32768 : 1];
uint32_t gSamples = 0;
uint32_t gMaxSamples = 0;
uint32_t gBytes = 0;
uint32_t gSyncAt = 0;
// A file was started by rawBegin and not yet closed by rawEnd.
bool gStarted = false;
// A write failed: the header says clean_stop 0.
bool gFailed = false;
const char* gNote = "";

void fillHeader(uint8_t whoami) {
  memset(&gHeader, 0, sizeof(gHeader));
  memcpy(gHeader.magic, "ICESLOG1", 8);
  gHeader.header_bytes = kHeaderBytes;
  gHeader.sample_bytes = kSampleBytes;
  gHeader.odr_hz = 500;
  gHeader.gyro_fs_dps = 2000;
  gHeader.accel_fs_g = 16;
  gHeader.gyro_bw_hz = 176;
  gHeader.accel_bw_hz = 218;
  gHeader.whoami = whoami;
  gHeader.t0_ms = millis();
  for (int i = 0; i < 4; ++i) {
    gHeader.hole_index[i] = 0xFFFFFFFFu;
  }
}

bool readHeader(IcesHeader& out) {
  FILE* file = fopen(kHeaderPath, "rb");
  if (file == nullptr) {
    return false;
  }
  const bool ok = fread(&out, 1, sizeof(out), file) == sizeof(out) && memcmp(out.magic, "ICESLOG1", 8) == 0;
  fclose(file);
  return ok;
}

bool writeHeader() {
  FILE* file = fopen(kHeaderPath, "wb");
  if (file == nullptr) {
    return false;
  }
  bool ok = fwrite(&gHeader, 1, sizeof(gHeader), file) == sizeof(gHeader);
  ok = fflush(file) == 0 && ok;
  ok = fclose(file) == 0 && ok;
  if (!ok) {
    remove(kHeaderPath);
  }
  return ok;
}

// The file stays as it is: what was written before is kept. A full flash is
// not a failure: the file is whole, it only ends early.
void stopWriting(const char* note, bool failed) {
  gFailed = gFailed || failed;
  gNote = note;
  if (gFile != nullptr) {
    fclose(gFile);
    gFile = nullptr;
  }
}

}  // namespace

bool rawBegin(uint8_t whoami) {
  gSamples = 0;
  gBytes = 0;
  gStarted = false;
  gFailed = false;
  gNote = "";
  if (!kRawLog) {
    return false;
  }
  if (gFile != nullptr) {
    fclose(gFile);
    gFile = nullptr;
  }
  uint64_t freeBytes = 0;
  if (!reportFreeBytes(freeBytes) || freeBytes < kReserveBytes + sizeof(gIoBuf)) {
    gNote = "no room on the flash";
    return false;
  }
  const uint64_t room = (freeBytes - kReserveBytes - kHeaderBytes) / kSampleBytes;
  gMaxSamples = room > 0xFFFFFFFFull ? 0xFFFFFFFFu : static_cast<uint32_t>(room);
  remove(kHeaderPath);
  gFile = fopen(kPath, "w+b");
  if (gFile == nullptr) {
    gNote = "raw log did not open";
    return false;
  }
  setvbuf(gFile, reinterpret_cast<char*>(gIoBuf), _IOFBF, sizeof(gIoBuf));
  fillHeader(whoami);
  uint8_t blank[kHeaderBytes] = {};
  if (fwrite(blank, 1, sizeof(blank), gFile) != sizeof(blank)) {
    fclose(gFile);
    gFile = nullptr;
    remove(kPath);
    gNote = "raw log did not open";
    return false;
  }
  gBytes = kHeaderBytes;
  gSyncAt = millis();
  gStarted = true;
  return true;
}

void rawWrite(const RawSample& sample) {
  if (!kRawLog || gFile == nullptr) {
    return;
  }
  if (gSamples >= gMaxSamples) {
    stopWriting("raw log full, the report goes on", false);
    return;
  }
  if (fwrite(&sample, kSampleBytes, 1, gFile) != 1) {
    stopWriting("raw log write failed", true);
    return;
  }
  ++gSamples;
  gBytes = kHeaderBytes + gSamples * kSampleBytes;
  if (millis() - gSyncAt >= kSyncMs) {
    if (fflush(gFile) != 0) {
      stopWriting("raw log write failed", true);
      return;
    }
    gSyncAt = millis();
  }
}

void rawEnd(uint32_t overflow) {
  if (!kRawLog || !gStarted) {
    return;
  }
  gStarted = false;
  bool clean = !gFailed;
  if (gFile != nullptr) {
    clean = fflush(gFile) == 0 && clean;
    clean = fclose(gFile) == 0 && clean;
    gFile = nullptr;
  }
  gHeader.sample_count = gSamples;
  gHeader.overflow_count = overflow;
  gHeader.clean_stop = clean ? 1 : 0;
  gBytes = kHeaderBytes + gSamples * kSampleBytes;
  if (!writeHeader() && gNote[0] == '\0') {
    gNote = "raw log header not written";
  }
}

void rawDiscard() {
  if (!kRawLog) {
    return;
  }
  if (gFile != nullptr) {
    fclose(gFile);
    gFile = nullptr;
  }
  gStarted = false;
  remove(kPath);
  remove(kHeaderPath);
  gSamples = 0;
  gBytes = 0;
}

void rawNoteSize() {
  gBytes = 0;
  if (!kRawLog) {
    return;
  }
  FILE* file = fopen(kPath, "rb");
  if (file == nullptr) {
    return;
  }
  if (fseek(file, 0, SEEK_END) == 0) {
    const long size = ftell(file);
    // Whole samples only: a power loss can cut the last one.
    if (size >= static_cast<long>(kHeaderBytes)) {
      const uint32_t samples = (static_cast<uint32_t>(size) - kHeaderBytes) / kSampleBytes;
      gBytes = kHeaderBytes + samples * kSampleBytes;
    }
  }
  fclose(file);
}

uint32_t rawBytes() { return kRawLog ? gBytes : 0; }

const char* rawNote() { return gNote; }

bool rawStream(RawSink sink, void* context) {
  if (!kRawLog || gFile != nullptr || sink == nullptr || gBytes < kHeaderBytes) {
    return false;
  }
  FILE* input = fopen(kPath, "rb");
  if (input == nullptr) {
    return false;
  }
  IcesHeader header = {};
  const uint32_t samples = (gBytes - kHeaderBytes) / kSampleBytes;
  if (!readHeader(header)) {
    // Cut by a power loss: the header file was never written.
    fillHeader(0);
    header = gHeader;
    header.clean_stop = 0;
  }
  header.sample_count = samples;
  uint8_t chunk[1024];
  bool ok = true;
  uint32_t offset = 0;
  while (ok && offset < gBytes) {
    const uint32_t want = gBytes - offset < sizeof(chunk) ? gBytes - offset : sizeof(chunk);
    const size_t got = fread(chunk, 1, want, input);
    if (got == 0) {
      break;
    }
    if (offset < kHeaderBytes) {
      const uint32_t end = offset + got < kHeaderBytes ? offset + static_cast<uint32_t>(got) : kHeaderBytes;
      memcpy(chunk, reinterpret_cast<const uint8_t*>(&header) + offset, end - offset);
    }
    ok = sink(chunk, got, context);
    offset += static_cast<uint32_t>(got);
  }
  const bool erred = ferror(input) != 0;
  fclose(input);
  return ok && !erred && offset == gBytes;
}
