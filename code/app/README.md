# IceSense app

Training firmware for the Portenta H7, in place of `code/logger`. The M4 samples the IMU, the M7 computes the metrics, stores the report on flash and serves the phone page. Three toe taps start and end a training.

How to flash and test (hardware in the loop, phone, tap check) is in the root README, section *Flash and test*. How the metrics are computed is in [`metrics_explanation.md`](metrics_explanation.md). This file is about the firmware.

## Contents

1. [Architecture](#architecture)
2. [Training cycle](#training-cycle)
3. [Storage](#storage)
4. [Metrics](#metrics)
5. [Checked on the board](#checked-on-the-board)
6. [Page](#page)

## Architecture

```mermaid
flowchart LR
  IMU["MPU-6886<br/>500 Hz, ±16 g, ±2000 dps"] -->|I2C| M4
  subgraph M4 ["M4 core"]
    S["sampling"] --> T["tap detector<br/>lib/icesense_tap"]
  end
  M4 -->|"sample ring in SRAM4<br/>(src/common/shared.h)"| M7
  subgraph M7 ["M7 core"]
    E["metrics engine<br/>lib/icesense_metrics"] --> R["report_store"]
    W["Wi-Fi AP + HTTP<br/>wifi_ctl, control_http"]
  end
  R --> F[("QSPI flash<br/>report + raw log")]
  W <-->|"http://192.168.4.1"| P["phone page<br/>web/"]
  U["computer (HITL)<br/>usb_source"] -.->|USB| E
```

| Part | Where | Does |
| --- | --- | --- |
| Sampling, taps | `src/m4/` | reads the IMU at 500 Hz, finds the three toe taps |
| Engine | `lib/icesense_metrics/` | activity, strides, spins, jumps, falls. Plain C++: the same code runs on the board and on the computer |
| Thresholds | `lib/icesense_metrics/include/icesense/config.h` | every constant, with the measurement behind it |
| Report, raw log | `src/m7/report_store`, `raw_log` | QSPI flash, survive a power loss |
| Page | `web/` → `src/m7/page_data.h` | the phone app, served by the M7 |

The sensor is sampled at 500 Hz: the accelerometer bandwidth is then 218 Hz and the gyroscope's 176 Hz. That leaves room above the 50 Hz high-pass that hears the blade. At 250 Hz the band above 50 Hz shrinks to 99 Hz; at 100 Hz the accelerometer filter stops at 45 Hz and the blade is lost.

## Training cycle

```mermaid
stateDiagram-v2
  [*] --> Ready: power on
  Ready --> Waiting: Start training
  Waiting --> Training: three toe taps
  Waiting --> Ready: Cancel
  Training --> Results: three toe taps (or Stop, live build)
  Results --> Waiting: New training session
  Ready: Ready, page on, metrics empty
  Waiting: Waiting, M4 listens for the taps only
  Training: Training, M4 samples, M7 computes
  Results: Results, report on the page
```

```mermaid
sequenceDiagram
  participant P as Phone
  participant M7
  participant M4
  participant F as QSPI flash
  P->>M7: Start training
  M7->>M4: start
  M4->>M4: listen for the taps only
  M4-->>M7: three toe taps
  M7-->>P: beep, "Start training signal received"
  loop every stretch of samples
    M4->>M7: wake, data ready
    M7->>F: events, summary every 10 s
  end
  M4-->>M7: three toe taps
  M7->>F: close report
  P->>M7: open page
  M7-->>P: report
```

Two builds, chosen with `ICESENSE_LIVE`: `platformio.ini` sets 1, and `tools/inject_real_data.py flash usb|imu wifi-off` flashes 0 (it puts the file back afterwards).

| | Live build (`=1`, default) | Product build (`=0`, `wifi-off`) |
| --- | --- | --- |
| Wi-Fi on the ice | on, the page updates every 0.4 s | off, back on at the end |
| End of training | three toe taps or Stop on the page | three toe taps |
| Start | three toe taps after Start training | same |

The walk to the ice is never in the report: from Start to the third tap the M4 passes no sample to the M7. The training starts 0.56 s after the third tap.

**USB build (hardware in the loop).** Same training, with the samples from the computer instead of the sensor. `tools/stream_imu.py` plays a log as the sensor, so Start waits for taps in the stream. `tools/inject_real_data.py` starts with `ICESNEW` (no taps needed), ends with `E` and reads the report back. `ICESGET` prints the report the board holds.

## Storage

```mermaid
flowchart LR
  E["engine"] -->|"each finished event, 44 B"| L["report.log<br/>append only"]
  E -->|"every 10 s and on each spin or jump"| S["report.evt 408 B<br/>report.sum 32 B"]
  E -.->|"build with raw"| B["session.bin<br/>raw 500 Hz, 6000 B/s"]
  L & S & B --> Q[("QSPI flash<br/>14.5 MB LittleFS")]
```

| What | Size | Holds |
| --- | --- | --- |
| Events (`report.log`) | 44 B each | about 290 000 events: more than 1000 hours of training at the session 2 rate |
| Summary (`report.evt`, `report.sum`) | 440 B | totals, times, cadence. Rewritten, so a power loss costs at most 10 s |
| Raw log (`session.bin`, only with `raw`) | 6000 B/s | about 40 min per training. Stops 256 KB before the end, so the report always fits |

- **No limit on the training.** The engine keeps totals and hands out each event once; the page reads the summary every second and only new events (`/events?from=N`). Session 2 repeated ten times (72 min) gives exactly ten times its totals.
- **Power loss.** The page marks the report as interrupted, and the totals are counted again from `report.log`, which is always ahead of the summary.
- **Wear.** About 3700 blocks of 4 KB, 100 000 erases each: one erase per block every 7 hours of training.
- **Limits left.** The 32-bit sample counter lasts 49 days. The real limit is the battery: an old 600 mAh LiPo lasts about 4 hours of training, less in the cold of the rink.
- **One QSPI device.** Report and Wi-Fi share it, so the flash is mounted 5 s after the Wi-Fi starts (an earlier mount fails with -4001).

Raw log details: same `ICESLOG1` format as `code/logger`, append only with a 32 KB buffer flushed every 2 s, header written at close in `session.hdr`. Downloads: **Download report** (`GET /report.json`) and **Download raw log** (`GET /raw`). `tools/check_raw.py` checks a downloaded file against the log sent over USB, byte for byte.

## Metrics

How every metric is computed, with the formulas, the figures from the real logs and the accuracy: [`metrics_explanation.md`](metrics_explanation.md). Every constant, with the measurement behind it, is in [`config.h`](lib/icesense_metrics/include/icesense/config.h).

The figures are drawn by `python3 tools/readme_figures.py`, with the same filters as the engine (`tools/icesense_signals.py`).

**Tap check.** `python3 tools/check_taps.py` builds the tap detector and the engine with clang and runs them on every log. It must find the three reference sequences (session 1-2 at 37.14 s, session1 at 11.60 s, session2 at 34.86 s) and nothing else, never end a training by mistake on the 11 logs, and give the same report with each tap sequence appended (33 cases). Run it after every change to the detector or the engine.

## Checked on the board

The board ran the USB build at 500 Hz; the computer ran the same engine on the same samples.

| Test | Board | Computer |
| --- | --- | --- |
| session 1-2 (taps) + session 2 twice, 16.1 min | start at 37.69 s; 929.42 s; 40 jumps, 10 spins, 3 pauses, 121 strides, 53 events | same, field by field |
| same log, power cut at 340 s | report interrupted, 12 events counted again from `report.log` | the first 12 events of the full run |
| session 3 log 7, 67 s | 4 case A jumps, flights 0.32, 0.32, 0.29, 0.30 s | same as `tools/session3.json` |
| session 2 ten times, 72 min | not run on the board | exactly ten times session 2 |

Do not replay faster than real time: at full USB speed the training thread takes the core and the page stops answering.

## Page

```text
web/index.html, style.css, app.js ──build_page.py──► src/m7/page_data.h ──► served at /
```

PlatformIO inlines `web/` before every build; do not edit `page_data.h`. To work on the page without the board:

```bash
python3 tools/web_preview.py                      # sample report
python3 tools/web_preview.py <report.json>        # any report
python3 tools/web_preview.py --state waiting      # ready, waiting, training, results, interrupted
python3 tools/web_preview.py --play 20            # replay a training 20x faster, as live
python3 tools/web_preview.py --board 192.168.4.1  # local page, data from the board
```

| Area | Shows |
| --- | --- |
| Scoreboard | time, jumps, spins, best jump, strides, falls, time moving |
| Best | the best of the training |
| Overview | jumps by type, spins, session timeline |
| Details | height over time, turns per jump, strides, moving and still, every jump |

One column on a phone, two from 960 px. Light and dark themes follow the system setting. When the start taps arrive the page beeps, says "Start training signal received" and vibrates (not on iPhones); the page must stay open with the screen on.

The seven metrics: active and still time, stride cadence, spins, jump count and type, flight time and height, turns per jump (experimental), height over the training (experimental). Landing quality was dropped: with one sure bad landing on video there was no threshold to set.
