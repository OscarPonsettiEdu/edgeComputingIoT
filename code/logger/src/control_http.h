#pragma once

#include <Arduino.h>
#include <stdint.h>

struct HttpSnapshot {
  bool sensorOk;
  bool synthetic;
  uint8_t whoami;
  bool mounted;
  const char* mountError;
  bool logging;
  bool stopping;
  bool fileReady;
  uint16_t odrHz;
  uint32_t samples;
  uint32_t overflow;
  uint64_t freeBytes;
  uint64_t totalBytes;
  uint32_t fileBytes;
  bool filePresent;
  bool m4Up;
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
};

using StartFn = bool (*)(uint16_t hz, char* error, size_t errorLength);
using StopFn = void (*)();
using DeleteFn = bool (*)();
using FileBytesFn = uint32_t (*)();
using ReadFn = int (*)(uint32_t offset, uint8_t* dest, size_t cap);

void httpBegin();
void httpSetHooks(StartFn startFn, StopFn stopFn);
void httpSetStorage(DeleteFn deleteFn, FileBytesFn bytesFn, ReadFn readFn);
// Serves at most one short request. Returns true when a client was handled.
bool httpPoll(const HttpSnapshot& snapshot);
// True once after the phone asked for a reboot. The caller resets the board.
bool httpConsumeReboot();
