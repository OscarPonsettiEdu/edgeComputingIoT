# edgeComputingIoT

Group project 2026-2027 IoT. IceSense logs MPU-6886 samples on the Portenta H7: the M4 writes `session.bin` on the QSPI flash, and the M7 serves a page over its own Wi-Fi. `code/n33` is an earlier USB logger and is not part of this setup.

## Layout

The repo has three top-level folders. Firmware for the Portenta is in `code/logger`. Documents sit next to the board they describe. `log/` holds sessions already captured on the computer.

```mermaid
flowchart TD
  repo[edgeComputingIoT]
  repo --> code[code]
  repo --> docs[docs]
  repo --> log[log]
  code --> logger["logger · Portenta H7"]
  code --> app[app]
  docs --> ice[IceSense]
  docs --> req[projectRequirements]
  docs --> dph7[portentaH7]
  log --> conv[bin_to_csv_converter.py]
  log --> synth[synthetic_test]
  log --> real[firstRealLog]
```

The log is a little-endian `ICESLOG1` file: a 64-byte header, then int16 samples `ax ay az gx gy gz`.

### `code/logger` — Portenta H7

Two PlatformIO environments. `portenta_h7_m7` is Wi-Fi and the phone page. `portenta_h7_m4` owns the sensor and the QSPI log. `ICESENSE_SYNTHETIC` in `platformio.ini` selects the M4 source: `1` fills a RAM FIFO, `0` reads the MPU-6886.

| Path | What it does |
| --- | --- |
| `platformio.ini` | M7 and M4 environments, synthetic flag |
| `src/main.cpp` | M7 access point, page, boots the M4 |
| `src/m4_main.cpp` | M4 acquisition and flash writer |
| `src/mpu6886.*` | MPU-6886 on D11/D12, and the RAM FIFO |
| `src/session_log.*` | LittleFS log and ICESLOG1 header |
| `src/control_http.*` | HTTP control |
| `src/page.*` | Phone page |
| `tools/flash.py` | Asks for the version, then builds and flashes both cores |
| `tools/session_to_csv.py` | `session.bin` to CSV |

### `docs/`

| Path | What it does |
| --- | --- |
| `IceSense/` | Design notes and plans |
| `projectRequirements/` | Course brief |
| `portentaH7/portenta/` | Portenta datasheet and full pinout |
| `portentaH7/gyroMPU6886/` | M5Stack MPU6886 datasheet and Grove pinout |
| `portentaH7/PortentaH7.step` | Board model |

### `log/`

| Path | What it does |
| --- | --- |
| `bin_to_csv_converter.py` | Window over the Portenta converter |
| `synthetic_test/` | Sample `session.bin` and `session.csv` |
| `firstRealLog/` | First on-ice recordings and the analysis notebook |

`firstRealLog/` is the real dataset. Sessions 1 and 2 are the first captures (`session.bin`, the CSV, and a plot). Session 3 is the one that works through the on-ice checklist in `docs/IceSense/logTask/checklist_pista.pdf`: still, slow and clean edge, strokes, toe stops and toe picks that are not jumps, the mid-session stop, upright and low spins, loop, toe loop, waltz, salchow, the repeated series, and the noisy edge. The nine logs are named in `session3/sequenza.txt`; the last two are extra spins. `Analysis/analysis.ipynb` is the measure-by-measure analysis of that session, checked against the matching videos. The videos stay in `videoPattinaggio/` on the machine that filmed them and are not in git.

## Portenta H7

High-density connector pinout. I2C0 is on J1: SDA is PH8 (J1-44), SCL is PH7 (J1-46).

![Portenta H7 pinout](docs/portentaH7/portenta/pinout.png)

The MPU6886 is the M5Stack Grove unit. Port A is I2C, left to right: SCL, SDA, 5V, GND.

![MPU6886 Grove pinout](docs/portentaH7/gyroMPU6886/pinout.png)

### Flash the board

Python 3 is already on a Mac. Install PlatformIO once, from any folder. The first build downloads the Portenta toolchain, so the machine needs a network.

```bash
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
```

Plug the Portenta in over USB. From `code/logger`:

```bash
python3 tools/flash.py
```

The script asks which firmware to write, saves that choice in `platformio.ini`, builds both cores, and flashes them.

```text
Versione da caricare sulla Portenta:
  1  sintetica   (senza IMU, FIFO in RAM)
  2  imu         (MPU-6886 su D11 e D12)
Scelta [1]:
```

Press Enter for the synthetic firmware. Type `2` for the MPU-6886 on D11 and D12. The same choice can be passed on the command line: `python3 tools/flash.py synthetic` or `python3 tools/flash.py imu`.

When the upload finishes, the board restarts and opens the access point. Join it from a phone:

- SSID `IceSense`, password `icesense`
- page at `http://192.168.4.1`

The synthetic page says there is no IMU, and Start fills the RAM FIFO. With the IMU firmware, Start stays off until `WHO_AM_I` is `0x19`. The page sets the rate, starts and stops the log, and downloads or deletes `/user/session.bin`.

Convert a downloaded log:

```bash
python3 tools/session_to_csv.py session.bin -o session.csv
```

From the repo root, the same conversion opens in a window:

```bash
python3 log/bin_to_csv_converter.py
```

## What is expected at delivery

The project is 40% of the final grade. All three items below are evaluated.

1. **Working prototype** of a complete IoT system (emphasis on design and edge devices)
   - Nodes + gateway (if required) + cloud
   - The prototype should showcase the final system

2. **10-page single-column report** including
   - System design
   - Description of the prototype design and implementation
   - Test results

3. **20-minute presentation** (including 2 minutes for questions)
   - A live demo is welcome but not required; a video is suggested if a live demo is not possible

**Upload on iCorsi** by **17 December 2026, 23:59**: report, presentation slides, and all developed code.

**Presentations:** 18 December 2026.

> **Warning:** Do not share this repository with anyone. If you do, I will find you.
