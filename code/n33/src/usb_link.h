#pragma once

#include <Arduino.h>
#include <stdint.h>

#include "ices_format.h"

struct UsbStatus {
  uint8_t sensorOk;
  uint8_t whoami;
  uint8_t logging;
  uint8_t ready;
  uint16_t odrHz;
  uint32_t samples;
  uint32_t overflow;
  uint32_t bytesSent;
};

struct UsbTrailer {
  uint32_t samples;
  uint32_t overflow;
  uint32_t usbDrops;
  uint32_t holeIndex[4];
  uint8_t cleanStop;
};

enum class UsbCommand : uint8_t { none, start, stop, clear };

class UsbLink {
 public:
  enum class SendResult : uint8_t { ok, busy, torn };

  void poll();
  UsbCommand takeCommand(uint16_t* hz);

  bool sendStatus(const UsbStatus& status);
  bool sendPreview(const int16_t sample[6]);
  SendResult sendSamples(uint32_t firstIndex, const int16_t* samples, uint16_t count);
  bool sendHeader(const IcesHeader& header);
  bool sendTrailer(const UsbTrailer& trailer);
  bool sendNak(const char* message);

 private:
  bool sendFrame(uint8_t type, const uint8_t* payload, uint16_t length);
  SendResult writeAll(const uint8_t* data, size_t length);

  uint8_t cmd_[8] = {};
  uint8_t cmdUsed_ = 0;
  bool cmdReady_ = false;
  uint8_t cmdType_ = 0;
  uint16_t cmdHz_ = 0;
};
