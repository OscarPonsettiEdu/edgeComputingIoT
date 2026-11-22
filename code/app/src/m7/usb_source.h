#pragma once

#include "icesense/engine.h"
#include "icesense/tap.h"

// Hardware-in-the-loop input. Outside a training the host sends ICESNEW and
// the board answers TRAINING once a new training has started. Then the host
// sends ICESUSB, blocks of raw int16 samples, and 'E'. The report is written
// back only after 'E', so the host can finish sending before it reads.
// waitTaps: the stream waits for three toe taps before the metrics start,
// like the sensor build. Otherwise the first sample is the start.
void usbReset(bool waitTaps);
// True while a training started with ICESTAP waits for its taps.
bool usbWaiting();
// True when the training ended: 'E' from the host, or three toe taps in a
// training that started with the taps (or any training in the product build).
bool usbPoll(icesense::Engine& engine, icesense::TapDetector& taps);
// First sample of the toe taps that ended the training, minus a margin, or -1.
int usbTapCut();
// Latest sample in g and dps. False until the first block arrives.
bool usbPreview(float& ax, float& ay, float& az, float& gx, float& gy, float& gz);
// True while sample bytes have arrived in the last moment.
bool usbReceiving(uint32_t nowMs);
// Outside a training only. ICESTAP starts a new training that waits for the
// three toe taps in the log, like the sensor build. ICESNEW starts one at
// once, for the old logs without taps. ICESGET prints the report the board
// holds, the one loaded from flash after a reboot.
enum class UsbCmd { None, New, NewTaps, Get };
UsbCmd usbCommand();
void usbAckTraining();
