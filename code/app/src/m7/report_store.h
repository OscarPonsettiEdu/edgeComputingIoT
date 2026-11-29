#pragma once

#include <stdint.h>

#include "icesense/engine.h"

// Three files on the QSPI flash. report.evt is the Report image: totals,
// cadence, times, a few hundred bytes rewritten in place. report.sum is a small
// header with the open/closed state and the training id. report.log takes
// every finished event at the end, so a training has no limit on its length:
// the partition holds about 280 000 events.
bool reportMount();
void reportUnmount();
bool reportMounted();
// The last mount error: QSPI init, partition or LittleFS. 0 when mounted.
int reportMountError();
// Also counts the totals again from report.log.
bool reportLoad(icesense::Report& report, bool& open, uint32_t& sid);
bool reportSave(const icesense::Report& report, bool closed, uint32_t sid);
bool reportAppend(const icesense::Event& event);
int reportEvents();
int reportReadEvents(int from, icesense::Event* out, int max);
// A new training: removes the report, its events and the raw log.
bool reportErase();
// Free bytes on the partition, for the raw log. False when not mounted.
bool reportFreeBytes(uint64_t& freeBytes);
