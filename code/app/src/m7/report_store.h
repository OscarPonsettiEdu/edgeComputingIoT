#pragma once

#include "icesense/engine.h"

// Two files. report.evt is the Report image. report.sum is a small header
// with the open/closed state, rewritten in place. Both are a few kilobytes,
// so rewriting them is not the session.bin problem.
bool reportMount();
void reportUnmount();
bool reportMounted();
bool reportLoad(icesense::Report& report, bool& open);
bool reportSave(const icesense::Report& report, bool closed);
bool reportErase();
