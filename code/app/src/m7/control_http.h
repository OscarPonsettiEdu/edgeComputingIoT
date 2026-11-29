#pragma once

#include <Arduino.h>
#include <stddef.h>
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
  const char* rawNote;
  uint32_t sid;
};

using VoidFn = void (*)();
using RawSinkFn = bool (*)(const uint8_t* data, size_t length, void* context);
// Streams the raw log through the sink. False if it stopped early.
using RawFn = bool (*)(RawSinkFn sink, void* context);
// Writes the whole report: the summary and every stored event, as JSON.
using FullFn = void (*)(Print& out);
using PrepareFn = bool (*)();
using EventsFn = int (*)(int from, char* dest, int cap);

void httpBegin();
void httpSetHooks(VoidFn startFn, VoidFn newerFn, VoidFn powerFn);
void httpSetStop(VoidFn stopFn);
// GET /raw streams the raw log of the last training, once it is closed.
void httpSetRaw(RawFn rawFn, PrepareFn prepareFn);
// GET /report.json sends the whole report as a file.
void httpSetFull(FullFn fullFn);
// GET /events?from=N answers with the stored events from N on.
void httpSetEvents(EventsFn eventsFn);
bool httpPoll(const HttpSnapshot& snapshot);
bool httpConsumeReboot();
bool httpConsumePower();
