#pragma once

#include "icesense/engine.h"
#include "icesense/tap.h"

// Hardware-in-the-loop input. The host sends ICESUSB, then blocks of raw
// int16 samples, then 'E'. The report is written back only after 'E', so the
// host can finish sending before it reads.
void usbReset();
// True when the host closed the stream. Taps alone do not print the report.
bool usbPoll(icesense::Engine& engine, icesense::TapDetector& taps);
// Latest sample in g and dps. False until the first block arrives.
bool usbPreview(float& ax, float& ay, float& az, float& gx, float& gy, float& gz);
// True while sample bytes have arrived in the last moment.
bool usbReceiving(uint32_t nowMs);
void usbWriteReport(const char* json);
