#pragma once

#include <stdint.h>

#include "icesense/engine.h"

// Optional raw session, same ICESLOG1 layout as the logger. The header is
// written to a small sidecar so closing does not rewrite the sample file.
void rawBegin();
void rawWrite(const icesense::Sample& sample);
void rawEnd(uint32_t samples, uint32_t overflow);
// Size of an existing session.bin. Call while the filesystem is mounted.
void rawNoteSize();
uint32_t rawBytes();
bool rawRead(uint32_t offset, uint8_t* dest, uint32_t length, uint32_t* got);
