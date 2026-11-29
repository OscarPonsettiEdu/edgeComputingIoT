#pragma once

#include <stddef.h>
#include <stdint.h>

#include "shared.h"

// Raw log of the training, next to the report: the same ICESLOG1 session.bin
// as code/logger, with its tested way of writing and serving it.
//
// - Append only. The first 64 bytes stay blank and the real header goes to
//   /user/session.hdr on close: rewriting byte 0 of a long LittleFS file
//   copies every block and holds the close for minutes.
// - 32 KB stdio buffer and a flush every 2 s: a power loss costs the last
//   2 s at most. The M4 ring (8 s) covers the flash erases on the sensor
//   build, the USB host waits on the HITL build.
// - It never takes the room of the report: it stops kReserveBytes before
//   the partition is full, and the training goes on without it.
// - The download opens the file once and streams it in 1 KB chunks.
//
// Every sample that reaches the engine is written as it came, the int16
// values of the sensor (or of the USB stream), so a replay of the file gives
// the same report. Off when ICESENSE_RAW_LOG=0: every call returns at once.

// Starts a new session.bin. whoami goes to the header (0 on the USB build).
// False when the raw log is off or the file could not start; the training
// runs anyway.
bool rawBegin(uint8_t whoami);
void rawWrite(const RawSample& sample);
// Closes the file and writes the header with the samples and the overflows.
void rawEnd(uint32_t overflow);
// A training cancelled before its first sample: closes and removes the file.
void rawDiscard();
// Size of an existing session.bin, after a boot. Call while mounted.
void rawNoteSize();
// Bytes the download will send, header included. 0 when there is no log.
uint32_t rawBytes();
// Why the raw log stopped or did not start, "" when all is well.
const char* rawNote();

using RawSink = bool (*)(const uint8_t* data, size_t length, void* context);
// Sends the closed file through sink, the header painted over the blank
// first 64 bytes. A log cut by a power loss has no header file: one is made
// from the file size, with clean_stop 0.
bool rawStream(RawSink sink, void* context);
