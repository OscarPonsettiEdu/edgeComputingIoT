#include "session_log.h"

#include <stdio.h>
#include <string.h>

#include "BlockDevice.h"
#include "LittleFileSystem.h"
#include "MBRBlockDevice.h"

SessionLog sessionLog;

namespace {

mbed::BlockDevice* gRoot = nullptr;
mbed::MBRBlockDevice* gUser = nullptr;
mbed::LittleFileSystem* gFs = nullptr;

void setError(char* dest, size_t length, const char* text) {
  strncpy(dest, text, length - 1);
  dest[length - 1] = '\0';
}

}  // namespace

bool SessionLog::mount() {
  mounted_ = false;
  gRoot = mbed::BlockDevice::get_default_instance();
  if (gRoot == nullptr) {
    setError(mountError_, sizeof(mountError_), "nessun block device");
    return false;
  }
  const int initErr = gRoot->init();
  if (initErr != 0) {
    snprintf(mountError_, sizeof(mountError_), "init flash %d", initErr);
    return false;
  }
  const auto size = gRoot->size();
  // The user log must sit on the 16 MB QSPI, never on the 2 MB program flash.
  if (size < 14 * 1024 * 1024) {
    snprintf(mountError_, sizeof(mountError_), "flash %lu byte, attesa la QSPI",
             static_cast<unsigned long>(size));
    return false;
  }

  gUser = new mbed::MBRBlockDevice(gRoot, 4);
  int partErr = gUser->init();
  if (partErr == mbed::BD_ERROR_INVALID_PARTITION) {
    // Partition 4 is the 7 MB user area. The other MBR entries stay as they are,
    // so the Wi-Fi firmware in partition 1 is not rewritten.
    Serial.println("creo partizione utente 4");
    const int created = mbed::MBRBlockDevice::partition(
        gRoot, 4, 0x0B, 7 * 1024 * 1024, 14 * 1024 * 1024);
    delete gUser;
    gUser = nullptr;
    if (created != 0) {
      snprintf(mountError_, sizeof(mountError_), "partizione 4 non creata (%d)", created);
      return false;
    }
    gUser = new mbed::MBRBlockDevice(gRoot, 4);
    partErr = gUser->init();
  }
  if (partErr != 0) {
    snprintf(mountError_, sizeof(mountError_), "partizione 4 illeggibile (%d)", partErr);
    return false;
  }
  gUser->deinit();

  gFs = new mbed::LittleFileSystem("user");
  int mountErr = gFs->mount(gUser);
  if (mountErr != 0) {
    Serial.println("formatto LittleFS sulla partizione 4");
    mountErr = gFs->reformat(gUser);
  }
  if (mountErr != 0) {
    snprintf(mountError_, sizeof(mountError_), "LittleFS partizione 4 (%d)", mountErr);
    return false;
  }
  mounted_ = true;
  setError(mountError_, sizeof(mountError_), "");
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  Serial.print("QSPI ");
  Serial.print(static_cast<unsigned long>(size));
  if (space(&freeBytes, &totalBytes)) {
    Serial.print(" liberi ");
    Serial.print(static_cast<unsigned long>(freeBytes));
    Serial.print(" di ");
    Serial.println(static_cast<unsigned long>(totalBytes));
  } else {
    Serial.println(" spazio non letto");
  }
  return true;
}

bool SessionLog::space(uint64_t* freeBytes, uint64_t* totalBytes) {
  if (!mounted_ || gFs == nullptr || freeBytes == nullptr || totalBytes == nullptr) {
    return false;
  }
  struct statvfs stats = {};
  if (gFs->statvfs("/", &stats) != 0 || stats.f_bsize == 0) {
    return false;
  }
  const uint64_t unit = stats.f_frsize != 0 ? stats.f_frsize : stats.f_bsize;
  *totalBytes = static_cast<uint64_t>(stats.f_blocks) * unit;
  *freeBytes = static_cast<uint64_t>(stats.f_bavail) * unit;
  return true;
}

bool SessionLog::fileExists() const {
  if (!mounted_ || file_ != nullptr) {
    return file_ != nullptr;
  }
  FILE* probe = fopen(kPath, "rb");
  if (probe == nullptr) {
    return false;
  }
  fclose(probe);
  return true;
}

bool SessionLog::storedCounts(uint32_t* samples, uint32_t* overflow) const {
  if (samples == nullptr || overflow == nullptr || (!mounted_ && file_ == nullptr)) {
    return false;
  }
  if (file_ != nullptr) {
    *samples = header_.sample_count;
    *overflow = header_.overflow_count;
    return true;
  }
  FILE* stored = fopen(kPath, "rb");
  if (stored == nullptr) {
    return false;
  }
  IcesHeader storedHeader = {};
  const bool ok = fread(&storedHeader, 1, sizeof(storedHeader), stored) == sizeof(storedHeader) &&
                  memcmp(storedHeader.magic, "ICESLOG1", 8) == 0;
  fclose(stored);
  if (!ok) {
    return false;
  }
  *samples = storedHeader.sample_count;
  *overflow = storedHeader.overflow_count;
  return true;
}

uint32_t SessionLog::fileSize() const {
  if (!mounted_ && file_ == nullptr) {
    return 0;
  }
  if (file_ != nullptr) {
    const long here = ftell(file_);
    fseek(file_, 0, SEEK_END);
    const long end = ftell(file_);
    fseek(file_, here, SEEK_SET);
    return end > 0 ? static_cast<uint32_t>(end) : 0;
  }
  FILE* probe = fopen(kPath, "rb");
  if (probe == nullptr) {
    return 0;
  }
  fseek(probe, 0, SEEK_END);
  const long end = ftell(probe);
  fclose(probe);
  return end > 0 ? static_cast<uint32_t>(end) : 0;
}

void SessionLog::fillHeader(uint16_t odrHz, uint8_t whoami, uint16_t gyroBwHz, uint16_t accelBwHz) {
  memset(&header_, 0, sizeof(header_));
  memcpy(header_.magic, "ICESLOG1", 8);
  header_.header_bytes = sizeof(IcesHeader);
  header_.sample_bytes = 12;
  header_.odr_hz = odrHz;
  header_.gyro_fs_dps = 2000;
  header_.accel_fs_g = 16;
  header_.gyro_bw_hz = gyroBwHz;
  header_.accel_bw_hz = accelBwHz;
  header_.whoami = whoami;
  header_.clean_stop = 0;
  header_.t0_ms = millis();
  for (int i = 0; i < 4; ++i) {
    header_.hole_index[i] = 0xFFFFFFFFu;
  }
}

bool SessionLog::rewriteHeader() {
  if (file_ == nullptr) {
    return false;
  }
  const long end = ftell(file_);
  if (fseek(file_, 0, SEEK_SET) != 0) {
    return false;
  }
  const bool wrote = fwrite(&header_, 1, sizeof(header_), file_) == sizeof(header_);
  if (end >= 0) {
    fseek(file_, end, SEEK_SET);
  }
  fflush(file_);
  return wrote;
}

bool SessionLog::start(uint16_t odrHz, uint8_t whoami, uint16_t gyroBwHz, uint16_t accelBwHz) {
  if (!mounted_ || file_ != nullptr || fileExists()) {
    return false;
  }
  uint64_t freeBytes = 0;
  uint64_t totalBytes = 0;
  if (!space(&freeBytes, &totalBytes) || freeBytes < kMinFreeBytes + kChunkBytes) {
    return false;
  }
  file_ = fopen(kPath, "w+b");
  if (file_ == nullptr) {
    return false;
  }
  fillHeader(odrHz, whoami, gyroBwHz, accelBwHz);
  ringHead_ = 0;
  ringCount_ = 0;
  lastFlushMs_ = millis();
  if (!rewriteHeader()) {
    fclose(file_);
    file_ = nullptr;
    remove(kPath);
    return false;
  }
  return true;
}

bool SessionLog::pushSample(const int16_t sample[6]) {
  if (file_ == nullptr || ringCount_ + 12 > sizeof(ring_)) {
    return false;
  }
  const uint8_t* raw = reinterpret_cast<const uint8_t*>(sample);
  for (int i = 0; i < 12; ++i) {
    ring_[ringHead_] = raw[i];
    ringHead_ = (ringHead_ + 1) % sizeof(ring_);
  }
  ringCount_ += 12;
  header_.sample_count += 1;
  return true;
}

void SessionLog::noteOverflow() {
  if (header_.overflow_count < 4) {
    header_.hole_index[header_.overflow_count] = header_.sample_count;
  }
  header_.overflow_count += 1;
}

bool SessionLog::flush(bool force) {
  if (file_ == nullptr) {
    return false;
  }
  size_t bytes = 0;
  if (ringCount_ >= kChunkBytes) {
    bytes = kChunkBytes;
  } else if (force) {
    bytes = ringCount_ - (ringCount_ % 12);
  } else if (ringCount_ >= 12 && millis() - lastFlushMs_ >= 500) {
    bytes = ringCount_ - (ringCount_ % 12);
    if (bytes > kChunkBytes) {
      bytes = kChunkBytes;
    }
  }
  if (bytes == 0) {
    return true;
  }

  const size_t tail = (ringHead_ + sizeof(ring_) - ringCount_) % sizeof(ring_);
  uint8_t chunk[kChunkBytes];
  for (size_t i = 0; i < bytes; ++i) {
    chunk[i] = ring_[(tail + i) % sizeof(ring_)];
  }
  fseek(file_, 0, SEEK_END);
  if (fwrite(chunk, 1, bytes, file_) != bytes) {
    return false;
  }
  fflush(file_);
  ringCount_ -= bytes;
  lastFlushMs_ = millis();
  return rewriteHeader();
}

void SessionLog::stop() {
  if (file_ == nullptr) {
    return;
  }
  flush(true);
  header_.clean_stop = 1;
  rewriteHeader();
  fclose(file_);
  file_ = nullptr;
  ringCount_ = 0;
  ringHead_ = 0;
}

bool SessionLog::removeFile() {
  if (!mounted_ || file_ != nullptr) {
    return false;
  }
  if (!fileExists()) {
    return true;
  }
  return remove(kPath) == 0;
}

bool SessionLog::streamTo(bool (*writeFn)(const uint8_t* data, size_t length, void* context),
                          void* context) {
  if (file_ != nullptr || writeFn == nullptr) {
    return false;
  }
  FILE* input = fopen(kPath, "rb");
  if (input == nullptr) {
    return false;
  }
  uint8_t chunk[1024];
  bool ok = true;
  while (ok) {
    const size_t got = fread(chunk, 1, sizeof(chunk), input);
    if (got == 0) {
      break;
    }
    ok = writeFn(chunk, got, context);
  }
  const bool erred = ferror(input) != 0;
  fclose(input);
  return ok && !erred;
}
