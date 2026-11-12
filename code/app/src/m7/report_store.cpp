#include "report_store.h"

#include <Arduino.h>
#include <cstring>
#include <stdio.h>

#include "BlockDevice.h"
#include "LittleFileSystem.h"
#include "MBRBlockDevice.h"
#include "QSPIFBlockDevice.h"

namespace {

constexpr uint64_t kLogStart = 1ull * 1024 * 1024;
constexpr uint64_t kLogEnd = 15ull * 1024 * 1024 + 512 * 1024;
constexpr char kMagic[8] = {'I', 'C', 'E', 'S', 'R', 'E', 'P', '1'};
constexpr const char* kSum = "/user/report.sum";
constexpr const char* kEvt = "/user/report.evt";

struct SumDisk {
  char magic[8];
  uint32_t version;
  uint32_t reportBytes;
  uint32_t state;
};

mbed::BlockDevice* gRoot = nullptr;
mbed::MBRBlockDevice* gUser = nullptr;
mbed::LittleFileSystem* gFs = nullptr;
bool gMounted = false;
QSPIFBlockDevice* gQspi = nullptr;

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

bool writeSum(const icesense::Report& report, bool closed) {
  SumDisk sum = {};
  memcpy(sum.magic, kMagic, 8);
  sum.version = 1;
  sum.reportBytes = sizeof(report);
  sum.state = closed ? 2u : 1u;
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

}  // namespace

bool reportMount() {
  if (gMounted) {
    return true;
  }
  static QSPIFBlockDevice portentaQspi(PD_11, PD_12, PF_7, PD_13, PF_10, PG_6, 0, 40000000);
  gQspi = &portentaQspi;
  gRoot = gQspi;
  if (gRoot->init() != 0 || gRoot->size() < 14 * 1024 * 1024) {
    return false;
  }
  const int fitted = fitLogPartition(gRoot);
  gUser = new mbed::MBRBlockDevice(gRoot, 4);
  if (gUser->init() != 0) {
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

bool reportLoad(icesense::Report& report, bool& open) {
  open = false;
  if (!gMounted) {
    return false;
  }
  FILE* file = fopen(kSum, "rb");
  if (file == nullptr) {
    return false;
  }
  SumDisk sum = {};
  const bool headerOk = fread(&sum, sizeof(sum), 1, file) == 1;
  fclose(file);
  if (!headerOk || memcmp(sum.magic, kMagic, 8) != 0 || sum.reportBytes != sizeof(report)) {
    return false;
  }
  file = fopen(kEvt, "rb");
  if (file == nullptr) {
    return false;
  }
  const bool bodyOk = fread(&report, sizeof(report), 1, file) == 1;
  fclose(file);
  if (!bodyOk) {
    return false;
  }
  open = sum.state == 1;
  return true;
}

bool reportSave(const icesense::Report& report, bool closed) {
  if (!gMounted) {
    return false;
  }
  return writeSum(report, closed);
}

bool reportErase() {
  if (!gMounted) {
    return false;
  }
  remove(kSum);
  remove(kEvt);
  remove("/user/session.bin");
  remove("/user/session.hdr");
  return true;
}
