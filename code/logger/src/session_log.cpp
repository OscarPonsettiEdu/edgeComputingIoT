#include "session_log.h"

#include <stdio.h>
#include <string.h>

#include "filesystem/Dir.h"
#include "rtos/Mutex.h"

#include "BlockDevice.h"
#include "LittleFileSystem.h"
#include "MBRBlockDevice.h"
#if defined(CORE_CM4)
#include "QSPIFBlockDevice.h"
#endif

// USB belongs to the M7. Printing from the M4 would fight that port.
#if defined(CORE_CM4)
namespace {
struct QuietLog {
  template <typename T>
  void print(const T&) {}
  template <typename T>
  void println(const T&) {}
  void println() {}
};
QuietLog iceQuiet;
}  // namespace
#define Serial iceQuiet
#endif

SessionLog sessionLog;

rtos::Mutex& ringLock() {
  static rtos::Mutex lock;
  return lock;
}

namespace {

mbed::BlockDevice* gRoot = nullptr;
mbed::MBRBlockDevice* gUser = nullptr;
mbed::LittleFileSystem* gFs = nullptr;

// QSPI is 16 MB. Partition 1 (through 1 MB) is the Wi-Fi FAT filesystem.
// The radio's memory-mapped firmware starts at 15.5 MB. The log takes
// everything between those two regions: OTA, KVStore, the old 7 MB user
// area and the unused gap.
constexpr uint64_t kLogStart = 1ull * 1024 * 1024;
constexpr uint64_t kLogEnd = 15ull * 1024 * 1024 + 512 * 1024;
// LittleFS stores a file as a reverse chain of blocks. Writing byte 0 after
// the chain has grown copies every later block, so a long session.bin spends
// minutes closing. The real header lives in this small file instead.
constexpr const char* kHeaderPath = "/user/session.hdr";

uint32_t readLe32(const uint8_t* bytes) {
  return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) |
         (static_cast<uint32_t>(bytes[2]) << 16) | (static_cast<uint32_t>(bytes[3]) << 24);
}

void writeLe32(uint8_t* bytes, uint32_t value) {
  bytes[0] = static_cast<uint8_t>(value);
  bytes[1] = static_cast<uint8_t>(value >> 8);
  bytes[2] = static_cast<uint8_t>(value >> 16);
  bytes[3] = static_cast<uint8_t>(value >> 24);
}

void writePartition(uint8_t* entry, uint8_t type, uint64_t start, uint64_t stop, uint32_t sector) {
  memset(entry, 0, 16);
  if (type == 0 || stop <= start || sector == 0) {
    return;
  }
  const uint32_t sectorStart = static_cast<uint32_t>(start / sector);
  const uint32_t sectorCount = static_cast<uint32_t>((stop - start) / sector);
  entry[1] = 0x01;
  entry[2] = 0x01;
  entry[4] = type;
  entry[5] = 0xFE;
  entry[6] = 0xFF;
  entry[7] = 0xFF;
  writeLe32(entry + 8, sectorStart);
  writeLe32(entry + 12, sectorCount);
}

// Returns 1 if the table changed, 0 if it already matched, -1 on error.
// Only the first erase block is rewritten, and partition 1 is left as it is.
int fitLogPartition(mbed::BlockDevice* root, char* error, size_t length) {
  const uint32_t erase = root->get_erase_size();
  if (erase < 512 || erase > 65536) {
    snprintf(error, length, "erase %lu", static_cast<unsigned long>(erase));
    return -1;
  }
  uint8_t* sector = new uint8_t[erase];
  int err = root->read(sector, 0, erase);
  if (err != 0 || sector[510] != 0x55 || sector[511] != 0xAA) {
    snprintf(error, length, "MBR err %d sig %02X%02X", err, sector[510], sector[511]);
    delete[] sector;
    return -1;
  }

  const uint64_t block = erase;
  const uint8_t* wifi = sector + 446;
  const uint64_t wifiStart = static_cast<uint64_t>(readLe32(wifi + 8)) * block;
  const uint64_t wifiBytes = static_cast<uint64_t>(readLe32(wifi + 12)) * block;
  if (wifi[4] == 0 || wifiBytes < 256 * 1024 || wifiStart + wifiBytes > kLogStart) {
    snprintf(error, length, "wifi %02X %lu+%lu", wifi[4], static_cast<unsigned long>(wifiStart),
             static_cast<unsigned long>(wifiBytes));
    delete[] sector;
    return -1;
  }

  const uint8_t* slot2 = sector + 446 + 16;
  const uint8_t* slot3 = sector + 446 + 32;
  const uint8_t* slot4 = sector + 446 + 48;
  const uint64_t logStart = static_cast<uint64_t>(readLe32(slot4 + 8)) * block;
  const uint64_t logBytes = static_cast<uint64_t>(readLe32(slot4 + 12)) * block;
  const bool ready = slot2[4] == 0 && slot3[4] == 0 && slot4[4] == 0x0B && logStart == kLogStart &&
                     logStart + logBytes == kLogEnd;
  if (ready) {
    delete[] sector;
    return 0;
  }

  memset(sector + 446 + 16, 0, 32);
  writePartition(sector + 446 + 48, 0x0B, kLogStart, kLogEnd, erase);
  Serial.print("tabella log da 1 MB a 15.5 MB, settore ");
  Serial.println(erase);
  err = root->erase(0, erase);
  if (err == 0) {
    err = root->program(sector, 0, erase);
  }
  delete[] sector;
  return err == 0 ? 1 : -1;
}

void setError(char* dest, size_t length, const char* text) {
  strncpy(dest, text, length - 1);
  dest[length - 1] = '\0';
}

}  // namespace

bool SessionLog::mount() {
  mounted_ = false;
#if defined(CORE_CM4)
  // The generic M4 board file marks QSPI_FLASH1_* as NC, so the default
  // block device never reaches the Portenta flash (RM0399 QUADSPI, AN4760).
  // These are the pins in the Portenta H7 variant: IO0..IO3, clock, chip select.
  static QSPIFBlockDevice portentaQspi(PD_11, PD_12, PF_7, PD_13, PF_10, PG_6, 0, 40000000);
  gRoot = &portentaQspi;
#else
  gRoot = mbed::BlockDevice::get_default_instance();
#endif
  if (gRoot == nullptr) {
    setError(mountError_, sizeof(mountError_), "no block device");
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
    snprintf(mountError_, sizeof(mountError_), "flash %lu bytes, expected QSPI",
             static_cast<unsigned long>(size));
    return false;
  }

  const int fitted = fitLogPartition(gRoot, mountError_, sizeof(mountError_));
  if (fitted < 0) {
    Serial.println(mountError_);
  }

  gUser = new mbed::MBRBlockDevice(gRoot, 4);
  const int partErr = gUser->init();
  if (partErr != 0) {
    snprintf(mountError_, sizeof(mountError_), "log partition unreadable (%d)", partErr);
    return false;
  }
  gUser->deinit();

  gFs = new mbed::LittleFileSystem("user");
  int mountErr = fitted > 0 ? -1 : gFs->mount(gUser);
  if (mountErr != 0) {
    Serial.println("formatto il log su 14.5 MB");
    mountErr = gFs->reformat(gUser);
  }
  if (mountErr != 0) {
    snprintf(mountError_, sizeof(mountError_), "LittleFS partition 4 (%d)", mountErr);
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
  logContents();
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

void SessionLog::logContents() const {
  if (!mounted_ || gFs == nullptr) {
    Serial.println("contenuto: partizione non montata");
    return;
  }
  mbed::Dir dir;
  if (dir.open(gFs, "/") != 0) {
    Serial.println("contenuto: /user illeggibile");
    return;
  }
  int count = 0;
  while (true) {
    struct dirent entry = {};
    if (dir.read(&entry) != 1) {
      break;
    }
    if (strcmp(entry.d_name, ".") == 0 || strcmp(entry.d_name, "..") == 0) {
      continue;
    }
    char path[96];
    snprintf(path, sizeof(path), "/user/%.80s", entry.d_name);
    struct stat info = {};
    const int statResult = gFs->stat(entry.d_name, &info);
    Serial.print("contenuto ");
    Serial.print(entry.d_name);
    Serial.print(" stat=");
    Serial.println(statResult == 0 ? static_cast<long>(info.st_size) : -1L);
    long size = -1;
    FILE* probe = fopen(path, "rb");
    if (probe != nullptr) {
      if (fseek(probe, 0, SEEK_END) == 0) {
        size = ftell(probe);
      }
      fclose(probe);
    }
    Serial.print("contenuto ");
    Serial.print(entry.d_name);
    Serial.print(" ");
    Serial.print(size >= 0 ? static_cast<unsigned long>(size) : 0ul);
    Serial.println(" byte");
    count += 1;
  }
  dir.close();
  if (count == 0) {
    Serial.println("contenuto: nessun file");
  }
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

bool SessionLog::readSidecar(IcesHeader* out) const {
  FILE* hdr = fopen(kHeaderPath, "rb");
  if (hdr == nullptr) {
    return false;
  }
  const bool ok = fread(out, 1, sizeof(*out), hdr) == sizeof(*out) &&
                  memcmp(out->magic, "ICESLOG1", 8) == 0;
  fclose(hdr);
  return ok;
}

bool SessionLog::loadCommittedHeader(IcesHeader* out) const {
  if (out == nullptr) {
    return false;
  }
  if (headerCommitted_ && memcmp(header_.magic, "ICESLOG1", 8) == 0) {
    *out = header_;
    return true;
  }
  return readSidecar(out);
}

void SessionLog::patchRead(uint8_t* dest, uint32_t offset, uint32_t length) const {
  if (dest == nullptr || length == 0 || offset >= sizeof(IcesHeader)) {
    return;
  }
  IcesHeader hdr = {};
  if (!loadCommittedHeader(&hdr)) {
    return;
  }
  const uint32_t end = offset + length < sizeof(hdr) ? offset + length : sizeof(hdr);
  memcpy(dest, reinterpret_cast<const uint8_t*>(&hdr) + offset, end - offset);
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
  IcesHeader storedHeader = {};
  if (loadCommittedHeader(&storedHeader)) {
    *samples = storedHeader.sample_count;
    *overflow = storedHeader.overflow_count;
    return true;
  }
  // Sessions closed by older firmware keep ICESLOG1 at byte 0 of the log.
  FILE* stored = fopen(kPath, "rb");
  if (stored == nullptr) {
    return false;
  }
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
    // fseek() here flushes the stdio buffer, so a status poll would program
    // the flash. The header counter already includes every accepted sample.
    return static_cast<uint32_t>(sizeof(IcesHeader) + header_.sample_count * 12u);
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

bool SessionLog::commitHeader() {
  FILE* hdr = fopen(kHeaderPath, "wb");
  if (hdr == nullptr) {
    return false;
  }
  bool ok = fwrite(&header_, 1, sizeof(header_), hdr) == sizeof(header_);
  if (fflush(hdr) != 0) {
    ok = false;
  }
  if (fclose(hdr) != 0) {
    ok = false;
  }
  if (!ok) {
    remove(kHeaderPath);
  }
  return ok;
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
  // Drop a header left by a log that is already gone, before the new file exists.
  headerCommitted_ = false;
  remove(kHeaderPath);
  file_ = fopen(kPath, "w+b");
  if (file_ != nullptr) {
    setvbuf(file_, reinterpret_cast<char*>(ioBuf_), _IOFBF, sizeof(ioBuf_));
  }
  if (file_ == nullptr) {
    return false;
  }
  fillHeader(odrHz, whoami, gyroBwHz, accelBwHz);
  ringHead_ = 0;
  ringCount_ = 0;
  lastFlushMs_ = millis();
  lastSyncMs_ = millis();
  // Reserve 64 bytes. Stop writes the real header beside the log; seeking
  // back here would copy the whole file.
  uint8_t blank[sizeof(IcesHeader)] = {};
  if (fwrite(blank, 1, sizeof(blank), file_) != sizeof(blank)) {
    fclose(file_);
    file_ = nullptr;
    remove(kPath);
    return false;
  }
  return true;
}

bool SessionLog::pushSample(const int16_t sample[6]) {
  rtos::Mutex& lock = ringLock();
  lock.lock();
  const bool fit = file_ != nullptr && ringCount_ + 12 <= sizeof(ring_);
  if (fit) {
    const uint8_t* raw = reinterpret_cast<const uint8_t*>(sample);
    for (int i = 0; i < 12; ++i) {
      ring_[ringHead_] = raw[i];
      ringHead_ = (ringHead_ + 1) % sizeof(ring_);
    }
    ringCount_ += 12;
    header_.sample_count += 1;
  }
  lock.unlock();
  return fit;
}

void SessionLog::noteOverflow() {
  rtos::Mutex& lock = ringLock();
  lock.lock();
  if (header_.overflow_count < 4) {
    header_.hole_index[header_.overflow_count] = header_.sample_count;
  }
  header_.overflow_count += 1;
  lock.unlock();
}

bool SessionLog::flush(bool force) {
  if (file_ == nullptr) {
    return false;
  }
  for (;;) {
    rtos::Mutex& lock = ringLock();
    lock.lock();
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
    uint8_t chunk[kChunkBytes];
    if (bytes > 0) {
      const size_t tail = (ringHead_ + sizeof(ring_) - ringCount_) % sizeof(ring_);
      for (size_t i = 0; i < bytes; ++i) {
        chunk[i] = ring_[(tail + i) % sizeof(ring_)];
      }
      ringCount_ -= bytes;
    }
    lock.unlock();
    if (bytes == 0) {
      break;
    }
    // Append only. Seeking back to the header here would program the
    // start of the file on every sync.
    if (fwrite(chunk, 1, bytes, file_) != bytes) {
      return false;
    }
    lastFlushMs_ = millis();
    if (!force) {
      break;
    }
  }
  if (!force && millis() - lastSyncMs_ < 2000) {
    return true;
  }
  if (fflush(file_) != 0) {
    return false;
  }
  lastSyncMs_ = millis();
  return true;
}

void SessionLog::stop() {
  if (file_ == nullptr) {
    return;
  }
  const bool flushed = flush(true);
  header_.clean_stop = flushed ? 1 : 0;
  fclose(file_);
  file_ = nullptr;
  ringCount_ = 0;
  ringHead_ = 0;
  // RAM copy still serves the download if the small write fails.
  headerCommitted_ = true;
  commitHeader();
}

bool SessionLog::removeFile() {
  if (!mounted_ || file_ != nullptr) {
    return false;
  }
  const bool hadBin = fileExists();
  if (hadBin && remove(kPath) != 0) {
    return false;
  }
  remove(kHeaderPath);
  headerCommitted_ = false;
  return true;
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
  uint32_t offset = 0;
  while (ok) {
    const size_t got = fread(chunk, 1, sizeof(chunk), input);
    if (got == 0) {
      break;
    }
    patchRead(chunk, offset, static_cast<uint32_t>(got));
    ok = writeFn(chunk, got, context);
    offset += static_cast<uint32_t>(got);
  }
  const bool erred = ferror(input) != 0;
  fclose(input);
  return ok && !erred;
}
