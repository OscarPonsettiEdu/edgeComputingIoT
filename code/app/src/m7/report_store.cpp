#include "report_store.h"

#include <Arduino.h>
#include <mbed.h>
#include <cstring>
#include <stdio.h>

#include "BlockDevice.h"
#include "LittleFileSystem.h"
#include "MBRBlockDevice.h"

namespace {

constexpr uint64_t kLogStart = 1ull * 1024 * 1024;
constexpr uint64_t kLogEnd = 15ull * 1024 * 1024 + 512 * 1024;
constexpr char kMagic[8] = {'I', 'C', 'E', 'S', 'R', 'E', 'P', '2'};
constexpr const char* kSum = "/user/report.sum";
constexpr const char* kEvt = "/user/report.evt";
constexpr const char* kLog = "/user/report.log";

struct SumDisk {
  char magic[8];
  uint32_t version;
  uint32_t reportBytes;
  uint32_t eventBytes;
  uint32_t state;
  uint32_t sid;
};

mbed::BlockDevice* gRoot = nullptr;
mbed::MBRBlockDevice* gUser = nullptr;
mbed::LittleFileSystem* gFs = nullptr;
bool gMounted = false;
int gMountError = 0;
int gEvents = 0;
// The train thread appends and saves, the page reads events: one at a time.
rtos::Mutex gLock;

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
  writeLe32(entry + 8, static_cast<uint32_t>(start / sector));
  writeLe32(entry + 12, static_cast<uint32_t>((stop - start) / sector));
  entry[1] = 0x01;
  entry[2] = 0x01;
  entry[4] = type;
  entry[5] = 0xFE;
  entry[6] = 0xFF;
  entry[7] = 0xFF;
}

int fitLogPartition(mbed::BlockDevice* root) {
  const uint32_t erase = root->get_erase_size();
  if (erase < 512 || erase > 65536) {
    return -1;
  }
  uint8_t* sector = new uint8_t[erase];
  int err = root->read(sector, 0, erase);
  if (err != 0 || sector[510] != 0x55 || sector[511] != 0xAA) {
    delete[] sector;
    return -1;
  }
  const uint8_t* wifi = sector + 446;
  const uint64_t wifiStart = static_cast<uint64_t>(readLe32(wifi + 8)) * erase;
  const uint64_t wifiBytes = static_cast<uint64_t>(readLe32(wifi + 12)) * erase;
  if (wifi[4] == 0 || wifiBytes < 256 * 1024 || wifiStart + wifiBytes > kLogStart) {
    delete[] sector;
    return -1;
  }
  const uint8_t* slot4 = sector + 446 + 48;
  const uint64_t logStart = static_cast<uint64_t>(readLe32(slot4 + 8)) * erase;
  const uint64_t logBytes = static_cast<uint64_t>(readLe32(slot4 + 12)) * erase;
  const bool ready = sector[446 + 16 + 4] == 0 && sector[446 + 32 + 4] == 0 && slot4[4] == 0x0B &&
                     logStart == kLogStart && logStart + logBytes == kLogEnd;
  if (ready) {
    delete[] sector;
    return 0;
  }
  memset(sector + 446 + 16, 0, 32);
  writePartition(sector + 446 + 48, 0x0B, kLogStart, kLogEnd, erase);
  err = root->erase(0, erase);
  if (err == 0) {
    err = root->program(sector, 0, erase);
  }
  delete[] sector;
  return err == 0 ? 1 : -1;
}

bool writeSum(const icesense::Report& report, bool closed, uint32_t sid) {
  SumDisk sum = {};
  memcpy(sum.magic, kMagic, 8);
  sum.version = 2;
  sum.reportBytes = sizeof(report);
  sum.eventBytes = sizeof(icesense::Event);
  sum.state = closed ? 2u : 1u;
  sum.sid = sid;
  FILE* file = fopen(kSum, "wb");
  if (file == nullptr) {
    return false;
  }
  const bool ok = fwrite(&sum, sizeof(sum), 1, file) == 1;
  fclose(file);
  if (!ok) {
    return false;
  }
  file = fopen(kEvt, "wb");
  if (file == nullptr) {
    return false;
  }
  const bool wrote = fwrite(&report, sizeof(report), 1, file) == 1;
  fclose(file);
  return wrote;
}

int countEvents() {
  FILE* file = fopen(kLog, "rb");
  if (file == nullptr) {
    return 0;
  }
  fseek(file, 0, SEEK_END);
  const long bytes = ftell(file);
  fclose(file);
  return bytes > 0 ? static_cast<int>(bytes / static_cast<long>(sizeof(icesense::Event))) : 0;
}

}  // namespace

bool reportMount() {
  if (gMounted) {
    return true;
  }
  // The M7 uses the default QSPI device, the one the Wi-Fi reads its firmware
  // from. mbed allows one QSPIFBlockDevice per chip select, so a second one
  // on the same pins fails to init with -4006 (device not unique).
  gRoot = mbed::BlockDevice::get_default_instance();
  if (gRoot == nullptr) {
    return false;
  }
  const int initError = gRoot->init();
  if (initError != 0 || gRoot->size() < 14 * 1024 * 1024) {
    gMountError = initError != 0 ? initError : -1;
    gRoot->deinit();
    gRoot = nullptr;
    return false;
  }
  const int fitted = fitLogPartition(gRoot);
  gUser = new mbed::MBRBlockDevice(gRoot, 4);
  gMountError = gUser->init();
  if (gMountError != 0) {
    delete gUser;
    gUser = nullptr;
    return false;
  }
  gUser->deinit();
  gFs = new mbed::LittleFileSystem("user");
  int err = fitted > 0 ? -1 : gFs->mount(gUser);
  if (err != 0) {
    err = gFs->reformat(gUser);
  }
  if (err != 0) {
    gMountError = err;
    delete gFs;
    delete gUser;
    gFs = nullptr;
    gUser = nullptr;
    return false;
  }
  gMounted = true;
  return true;
}

void reportUnmount() {
  if (gFs != nullptr) {
    gFs->unmount();
    delete gFs;
    gFs = nullptr;
  }
  if (gUser != nullptr) {
    gUser->deinit();
    delete gUser;
    gUser = nullptr;
  }
  if (gRoot != nullptr) {
    gRoot->deinit();
    gRoot = nullptr;
  }
  gMounted = false;
}

bool reportMounted() { return gMounted; }

int reportMountError() { return gMountError; }

bool reportLoad(icesense::Report& report, bool& open, uint32_t& sid) {
  open = false;
  sid = 0;
  if (!gMounted) {
    return false;
  }
  gLock.lock();
  bool ok = false;
  FILE* file = fopen(kSum, "rb");
  SumDisk sum = {};
  if (file != nullptr) {
    ok = fread(&sum, sizeof(sum), 1, file) == 1;
    fclose(file);
  }
  ok = ok && memcmp(sum.magic, kMagic, 8) == 0 && sum.reportBytes == sizeof(report) &&
       sum.eventBytes == sizeof(icesense::Event);
  if (ok) {
    file = fopen(kEvt, "rb");
    ok = file != nullptr && fread(&report, sizeof(report), 1, file) == 1;
    if (file != nullptr) {
      fclose(file);
    }
  }
  if (ok) {
    open = sum.state == 1;
    sid = sum.sid;
    // The summary is saved every 10 s, each event at once: after a power loss
    // the list is ahead, so the totals are counted again from it.
    gEvents = 0;
    report.pauseCount = report.spinCount = report.jumpCount = report.fallCount = 0;
    file = fopen(kLog, "rb");
    if (file != nullptr) {
      icesense::Event event;
      while (fread(&event, sizeof(event), 1, file) == 1) {
        ++gEvents;
        switch (event.kind) {
          case icesense::EventKind::Pause: ++report.pauseCount; break;
          case icesense::EventKind::Spin: ++report.spinCount; break;
          case icesense::EventKind::Jump: ++report.jumpCount; break;
          case icesense::EventKind::Fall: ++report.fallCount; break;
          default: break;
        }
      }
      fclose(file);
    }
  } else {
    gEvents = 0;
  }
  gLock.unlock();
  return ok;
}

bool reportSave(const icesense::Report& report, bool closed, uint32_t sid) {
  if (!gMounted) {
    return false;
  }
  gLock.lock();
  const bool ok = writeSum(report, closed, sid);
  gLock.unlock();
  return ok;
}

bool reportAppend(const icesense::Event& event) {
  if (!gMounted) {
    return false;
  }
  gLock.lock();
  FILE* file = fopen(kLog, "ab");
  bool ok = false;
  if (file != nullptr) {
    ok = fwrite(&event, sizeof(event), 1, file) == 1;
    fclose(file);
  }
  if (ok) {
    ++gEvents;
  }
  gLock.unlock();
  return ok;
}

int reportEvents() { return gEvents; }

int reportReadEvents(int from, icesense::Event* out, int max) {
  if (!gMounted || from < 0 || max <= 0) {
    return 0;
  }
  gLock.lock();
  int got = 0;
  FILE* file = fopen(kLog, "rb");
  if (file != nullptr) {
    if (fseek(file, static_cast<long>(from) * static_cast<long>(sizeof(icesense::Event)), SEEK_SET) == 0) {
      got = static_cast<int>(fread(out, sizeof(icesense::Event), static_cast<size_t>(max), file));
    }
    fclose(file);
  }
  gLock.unlock();
  return got;
}

bool reportErase() {
  if (!gMounted) {
    return false;
  }
  gLock.lock();
  remove(kSum);
  remove(kEvt);
  remove(kLog);
  remove("/user/session.bin");
  remove("/user/session.hdr");
  gEvents = 0;
  gLock.unlock();
  return true;
}

bool reportFreeBytes(uint64_t& freeBytes) {
  freeBytes = 0;
  if (!gMounted || gFs == nullptr) {
    return false;
  }
  struct statvfs stats = {};
  if (gFs->statvfs("/", &stats) != 0 || stats.f_bsize == 0) {
    return false;
  }
  const uint64_t unit = stats.f_frsize != 0 ? stats.f_frsize : stats.f_bsize;
  freeBytes = static_cast<uint64_t>(stats.f_bavail) * unit;
  return true;
}
