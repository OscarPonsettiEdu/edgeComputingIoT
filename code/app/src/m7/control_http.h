#pragma once

#include <stdint.h>

struct HttpSnapshot {
  const char* state;
  bool m4;
  bool sensor;
  bool usb;
  uint8_t whoami;
  uint32_t overflow;
  uint32_t fed;
  const char* error;
  float ax;
  float ay;
  float az;
  float gx;
  float gy;
  float gz;
  const char* reportJson;
  bool raw;
  uint32_t rawBytes;
};

using VoidFn = void (*)();
using ReadFn = int (*)(uint32_t offset, uint8_t* dest, uint32_t cap);
using PrepareFn = bool (*)();

void httpBegin();
void httpSetHooks(VoidFn startFn, VoidFn newerFn, VoidFn powerFn);
void httpSetRaw(ReadFn readFn, PrepareFn prepareFn);
bool httpPoll(const HttpSnapshot& snapshot);
bool httpConsumeReboot();
bool httpConsumePower();
