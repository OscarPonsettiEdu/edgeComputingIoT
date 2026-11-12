#pragma once

// Phase 0, deferred until a Portenta is attached:
//   1. Wi-Fi off then on, 20 times, with QSPI owned by the M7.
//   2. LittleFS append time while the radio is off.
//   3. Waking the M7 from the M4 with HSEM.
// The firmware already takes the fallback for (1): if the access point does
// not come back, the M7 resets. The report is closed before that reset, and
// the next boot opens it. The training thread waits on a thread flag fed by
// the main loop, which does not need the HSEM test.

bool wifiStart();
void wifiStop();
bool wifiIsUp();
// Drops a memory-mapped QSPI session so LittleFS can use indirect mode.
void qspiReleaseMap();
