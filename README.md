# edgeComputingIoT

Group project 2026-2027 IoT. IceSense logs MPU-6886 samples on the Portenta H7: the M4 writes `session.bin` on the QSPI flash, and the M7 serves a page over its own Wi-Fi. `code/n33` is an earlier USB logger and is not part of this setup.

## Layout

The repo has three top-level folders. Firmware for the Portenta is in `code/h7`. Documents sit next to the board they describe. `log/` holds sessions already captured on the computer.

```mermaid
flowchart TD
  repo[edgeComputingIoT]
  repo --> code[code]
  repo --> docs[docs]
  repo --> log[log]
  code --> h7["h7 · Portenta H7"]
  docs --> ice[IceSense]
  docs --> req[projectRequirements]
  docs --> dph7[portentaH7]
  log --> conv[bin_to_csv_converter.py]
  log --> synth[synthetic_test]
```

The log is a little-endian `ICESLOG1` file: a 64-byte header, then int16 samples `ax ay az gx gy gz`.

### `code/h7` — Portenta H7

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

## Portenta H7

High-density connector pinout. I2C0 is on J1: SDA is PH8 (J1-44), SCL is PH7 (J1-46).

![Portenta H7 pinout](docs/portentaH7/portenta/pinout.png)

The MPU6886 is the M5Stack Grove unit. Port A is I2C, left to right: SCL, SDA, 5V, GND.

![MPU6886 Grove pinout](docs/portentaH7/gyroMPU6886/pinout.png)

Plug the board in over USB. From `code/h7`, one script builds both cores and flashes them. It asks which M4 image to load and writes that choice into `platformio.ini`:

```bash
python3 tools/flash.py
```

```text
Versione da caricare sulla Portenta:
  1  sintetica   (senza IMU, FIFO in RAM)
  2  imu         (MPU-6886 su D11 e D12)
```

Press Enter for the synthetic image. The same choice can be passed directly:

```bash
python3 tools/flash.py synthetic
python3 tools/flash.py imu
```

The script uploads the M4 first (`0x08100000`), then the M7 (`0x08040000`). The M7 starts the access point and boots the M4. Join the phone after the board restarts:

- SSID `IceSense`, password `icesense`
- page at `http://192.168.4.1`

With the synthetic image the page says there is no IMU, and Start fills the RAM FIFO. With the IMU image, Start stays off until `WHO_AM_I` is `0x19`. The page sets the rate, starts and stops the log, and downloads or deletes `/user/session.bin`.

To flash by hand, set `ICESENSE_SYNTHETIC` to `1` or `0` in `platformio.ini`, then from `code/h7`:

```bash
pio run -e portenta_h7_m4 -t upload
pio run -e portenta_h7_m7 -t upload
pio device monitor -b 115200
```

The monitor prints the M4 boot line. Close it before another program opens the same serial port.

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
