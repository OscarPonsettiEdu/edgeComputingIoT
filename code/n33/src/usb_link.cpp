#include "usb_link.h"

#include <string.h>

namespace {

constexpr uint32_t kWriteBudgetMs = 20;

}  // namespace

UsbLink::SendResult UsbLink::writeAll(const uint8_t* data, size_t length) {
  size_t sent = 0;
  const uint32_t start = millis();
  while (sent < length && static_cast<uint32_t>(millis() - start) < kWriteBudgetMs) {
    const int space = Serial.availableForWrite();
    if (space <= 0) {
      continue;
    }
    const size_t chunk = static_cast<size_t>(space);
    const size_t n = Serial.write(data + sent, length - sent < chunk ? length - sent : chunk);
    if (n == 0) {
      break;
    }
    sent += n;
  }
  if (sent == length) {
    return SendResult::ok;
  }
  return sent == 0 ? SendResult::busy : SendResult::torn;
}

bool UsbLink::sendFrame(uint8_t type, const uint8_t* payload, uint16_t length) {
  uint8_t frame[5 + 6 + 20 * 12];
  const size_t total = static_cast<size_t>(5 + length);
  if (total > sizeof(frame)) {
    return false;
  }
  frame[0] = kUsbMagic0;
  frame[1] = kUsbMagic1;
  frame[2] = type;
  frame[3] = static_cast<uint8_t>(length & 0xFF);
  frame[4] = static_cast<uint8_t>((length >> 8) & 0xFF);
  if (length > 0 && payload != nullptr) {
    memcpy(frame + 5, payload, length);
  }
  return writeAll(frame, total) == SendResult::ok;
}

void UsbLink::poll() {
  while (Serial.available() > 0 && !cmdReady_) {
    const uint8_t byte = static_cast<uint8_t>(Serial.read());
    if (cmdUsed_ == 0) {
      if (byte == kUsbMagic0) {
        cmd_[cmdUsed_++] = byte;
      }
      continue;
    }
    if (cmdUsed_ == 1) {
      if (byte != kUsbMagic1) {
        cmdUsed_ = byte == kUsbMagic0 ? 1 : 0;
        if (cmdUsed_ == 1) {
          cmd_[0] = kUsbMagic0;
        }
        continue;
      }
      cmd_[cmdUsed_++] = byte;
      continue;
    }
    if (cmdUsed_ < sizeof(cmd_)) {
      cmd_[cmdUsed_++] = byte;
    }
    if (cmdUsed_ < 5) {
      continue;
    }
    const uint16_t length = static_cast<uint16_t>(cmd_[3] | (cmd_[4] << 8));
    const uint16_t total = static_cast<uint16_t>(5 + length);
    if (length > 2 || total > sizeof(cmd_)) {
      cmdUsed_ = 0;
      continue;
    }
    if (cmdUsed_ < total) {
      continue;
    }
    cmdType_ = cmd_[2];
    cmdHz_ = 0;
    if (cmdType_ == kCmdStart && length == 2) {
      cmdHz_ = static_cast<uint16_t>(cmd_[5] | (cmd_[6] << 8));
    }
    cmdReady_ = cmdType_ == kCmdStart || cmdType_ == kCmdStop || cmdType_ == kCmdClear;
    cmdUsed_ = 0;
  }
}

UsbCommand UsbLink::takeCommand(uint16_t* hz) {
  if (!cmdReady_) {
    return UsbCommand::none;
  }
  cmdReady_ = false;
  if (hz != nullptr) {
    *hz = cmdHz_;
  }
  if (cmdType_ == kCmdStart) {
    return UsbCommand::start;
  }
  if (cmdType_ == kCmdStop) {
    return UsbCommand::stop;
  }
  if (cmdType_ == kCmdClear) {
    return UsbCommand::clear;
  }
  return UsbCommand::none;
}

bool UsbLink::sendStatus(const UsbStatus& status) {
  uint8_t payload[18];
  payload[0] = status.sensorOk;
  payload[1] = status.whoami;
  payload[2] = status.logging;
  payload[3] = status.ready;
  payload[4] = static_cast<uint8_t>(status.odrHz & 0xFF);
  payload[5] = static_cast<uint8_t>((status.odrHz >> 8) & 0xFF);
  memcpy(payload + 6, &status.samples, 4);
  memcpy(payload + 10, &status.overflow, 4);
  memcpy(payload + 14, &status.bytesSent, 4);
  return sendFrame(kFrameStatus, payload, sizeof(payload));
}

bool UsbLink::sendPreview(const int16_t sample[6]) {
  return sendFrame(kFramePreview, reinterpret_cast<const uint8_t*>(sample), 12);
}

UsbLink::SendResult UsbLink::sendSamples(uint32_t firstIndex, const int16_t* samples, uint16_t count) {
  uint8_t payload[6 + 20 * 12];
  if (count == 0 || count > 20 || samples == nullptr) {
    return SendResult::torn;
  }
  memcpy(payload, &firstIndex, 4);
  payload[4] = static_cast<uint8_t>(count & 0xFF);
  payload[5] = static_cast<uint8_t>((count >> 8) & 0xFF);
  const uint16_t bytes = static_cast<uint16_t>(count * 12);
  memcpy(payload + 6, samples, bytes);
  uint8_t frame[5 + sizeof(payload)];
  const uint16_t length = static_cast<uint16_t>(6 + bytes);
  frame[0] = kUsbMagic0;
  frame[1] = kUsbMagic1;
  frame[2] = kFrameSamples;
  frame[3] = static_cast<uint8_t>(length & 0xFF);
  frame[4] = static_cast<uint8_t>((length >> 8) & 0xFF);
  memcpy(frame + 5, payload, length);
  return writeAll(frame, static_cast<size_t>(5 + length));
}

bool UsbLink::sendHeader(const IcesHeader& header) {
  return sendFrame(kFrameHeader, reinterpret_cast<const uint8_t*>(&header), sizeof(header));
}

bool UsbLink::sendTrailer(const UsbTrailer& trailer) {
  uint8_t payload[29] = {};
  memcpy(payload, &trailer.samples, 4);
  memcpy(payload + 4, &trailer.overflow, 4);
  memcpy(payload + 8, &trailer.usbDrops, 4);
  memcpy(payload + 12, trailer.holeIndex, 16);
  payload[28] = trailer.cleanStop;
  return sendFrame(kFrameTrailer, payload, sizeof(payload));
}

bool UsbLink::sendNak(const char* message) {
  const size_t length = message == nullptr ? 0 : strlen(message);
  const uint16_t n = length > 80 ? 80 : static_cast<uint16_t>(length);
  return sendFrame(kFrameNak, reinterpret_cast<const uint8_t*>(message), n);
}
