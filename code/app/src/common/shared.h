#pragma once

#include <stddef.h>
#include <stdint.h>

// SRAM4 holds the command and the status, one cache line each so the two
// cores never write the same line. The sample ring lives in SRAM D2.

constexpr uint32_t kShareMagic = 0x31454349u;
constexpr uint32_t kCmdStart = 1;
constexpr uint32_t kCmdStop = 2;
constexpr uint32_t kCmdOff = 3;

constexpr int kRingSamples = 4000;  // 8 s at 500 Hz
constexpr int kBlockSamples = 250;  // the M4 wakes the M7 every 0.5 s

#ifndef ICESENSE_SOURCE_USB
#define ICESENSE_SOURCE_USB 0
#endif
#ifndef ICESENSE_RAW_LOG
#define ICESENSE_RAW_LOG 0
#endif

constexpr bool kSourceUsb = ICESENSE_SOURCE_USB != 0;
constexpr bool kRawLog = ICESENSE_RAW_LOG != 0;

struct RawSample {
  int16_t ax;
  int16_t ay;
  int16_t az;
  int16_t gx;
  int16_t gy;
  int16_t gz;
};

struct ShareCmd {
  uint32_t seq;
  uint32_t cmd;
  uint32_t arg;
  uint32_t readIndex;
  uint32_t pad[4];
};

static_assert(sizeof(ShareCmd) == 32, "command block is one cache line");

struct ShareState {
  uint32_t magic;
  uint32_t ack;
  uint32_t result;
  uint32_t alive;
  uint32_t training;
  uint32_t taps;
  uint32_t overflow;
  uint32_t writeIndex;
  uint32_t sampleCount;
  uint32_t whoami;
  uint32_t blockSeq;
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
  char error[64];
};

inline ShareCmd* shareCmd() { return reinterpret_cast<ShareCmd*>(0x38000000); }

inline ShareState* shareState() { return reinterpret_cast<ShareState*>(0x38000020); }

inline RawSample* sampleRing() { return reinterpret_cast<RawSample*>(0x30000000); }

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
