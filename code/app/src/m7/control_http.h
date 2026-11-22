#pragma once

#include <stdint.h>

struct HttpSnapshot {
  const char* state;
  bool m4;
  bool sensor;
  bool usb;
  bool live;
  bool flash;
  bool waiting;  // started, waiting for the three toe taps
  bool tapEnd;   // the last training ended with three toe taps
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
using EventsFn = int (*)(int from, char* dest, int cap);

void httpBegin();
void httpSetHooks(VoidFn startFn, VoidFn newerFn, VoidFn powerFn);
void httpSetStop(VoidFn stopFn);
void httpSetRaw(ReadFn readFn, PrepareFn prepareFn);
// GET /events?from=N answers with the stored events from N on.
void httpSetEvents(EventsFn eventsFn);
bool httpPoll(const HttpSnapshot& snapshot);
bool httpConsumeReboot();
bool httpConsumePower();
