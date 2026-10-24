#pragma once

#include <stddef.h>
#include <stdint.h>

// SRAM4 is visible to both cores. The M7 only writes ShareCmd (one cache
// line). The M4 only writes ShareState. Mixing the two in one line would let
// the M7 cache overwrite the M4's counters.

static constexpr uint32_t kShareMagic = 0x31454349u;
static constexpr uint32_t kCmdStart = 1;
static constexpr uint32_t kCmdStop = 2;
static constexpr uint32_t kCmdDelete = 3;
static constexpr uint32_t kCmdRead = 4;
static constexpr size_t kShareChunk = 4096;

struct ShareCmd {
  uint32_t seq;
  uint32_t cmd;
  uint32_t arg;
  uint32_t pad[5];
};

static_assert(sizeof(ShareCmd) == 32, "command block is one cache line");

struct ShareState {
  uint32_t magic;
  uint32_t ack;
  uint32_t result;
  uint32_t alive;
  uint32_t logging;
  uint32_t mounted;
  uint32_t present;
  uint32_t ready;
  uint32_t synthetic;
  uint32_t samples;
  uint32_t overflow;
  uint32_t fileBytes;
  uint32_t freeLo;
  uint32_t freeHi;
  uint32_t totalLo;
  uint32_t totalHi;
  uint32_t odrHz;
  uint32_t readLen;
  uint32_t whoami;
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
  char error[64];
  // 1 while the file is still being closed. The page stays up; samples already stopped.
  uint32_t stopping;
  uint8_t padBeforeChunk[24];
  uint8_t chunk[kShareChunk];
};

static_assert(sizeof(ShareState) % 32 == 0, "state spans whole cache lines");
static_assert(offsetof(ShareState, chunk) % 32 == 0, "download chunk is aligned");

inline ShareCmd* shareCmd() { return reinterpret_cast<ShareCmd*>(0x38000000); }

inline ShareState* shareState() {
  return reinterpret_cast<ShareState*>(0x38000000 + sizeof(ShareCmd));
}

#if defined(CORE_CM7)
#include "stm32h7xx.h"

inline void shareClean(void* address, uint32_t bytes) {
  SCB_CleanDCache_by_Addr(reinterpret_cast<uint32_t*>(address), static_cast<int32_t>(bytes));
  __DSB();
}

inline void shareInvalidate(void* address, uint32_t bytes) {
  SCB_InvalidateDCache_by_Addr(reinterpret_cast<uint32_t*>(address), static_cast<int32_t>(bytes));
  __DSB();
}
#else
inline void shareClean(void*, uint32_t) {}
inline void shareInvalidate(void*, uint32_t) {}
#endif
