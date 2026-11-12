#pragma once

#include "icesense/engine.h"
#include "icesense/tap.h"

// Hardware-in-the-loop input. The host sends ICESUSB, then blocks of raw
// int16 samples, then 'E'. The report is written back only after 'E', so the
// host can finish sending before it reads.
void usbReset();
// True when the host closed the stream. Taps alone do not print the report.
bool usbPoll(icesense::Engine& engine, icesense::TapDetector& taps);
void usbWriteReport(const char* json);
