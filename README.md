# edgeComputingIoT

Group project 2026-2027 IoT. IceSense logs IMU samples on two boards: the Portenta H7 stores `session.bin` on the QSPI flash and serves a page over its own Wi-Fi, and the Nano 33 IoT streams the same file format over USB.

## Layout

The repo has three top-level folders. Firmware is split by board. Documents sit next to the board they describe. `log/` holds sessions already captured on the computer.

```mermaid
flowchart TD
  repo[edgeComputingIoT]
  repo --> code[code]
  repo --> docs[docs]
  repo --> log[log]
  code --> h7["h7 · Portenta H7"]
  code --> n33["n33 · Nano 33 IoT"]
  docs --> ice[IceSense]
  docs --> req[projectRequirements]
  docs --> dph7[portentaH7]
  docs --> dn33[n33]
  log --> conv[bin_to_csv_converter.py]
  log --> synth[synthetic_test]
```

Both boards write the same little-endian `ICESLOG1` file: a 64-byte header, then int16 samples `ax ay az gx gy gz`.

### `code/h7` — Portenta H7

PlatformIO environment `portenta_h7_m7`. The M7 logs to QSPI and serves the phone page.

| Path | What it does |
| --- | --- |
| `platformio.ini` | Board and serial speed |
| `src/main.cpp` | Acquisition, access point, synthetic USB input |
| `src/mpu6886.*` | MPU6886 driver |
| `src/session_log.*` | LittleFS log and ICESLOG1 header |
| `src/control_http.*` | HTTP control |
| `src/page.*` | Phone page |
| `tools/session_to_csv.py` | `session.bin` to CSV, MPU6886 scale |
| `tools/inject_synth.py` | Known 240-sample sequence over USB |

### `code/n33` — Nano 33 IoT

PlatformIO environment `nano_33_iot`. Samples leave over USB. The NINA radio stays in reset.

| Path | What it does |
| --- | --- |
| `platformio.ini` | Board and serial speed |
| `src/main.cpp` | Acquisition |
| `src/lsm6ds3.*` | LSM6DS3 driver |
| `src/usb_link.*` | Framed USB packets |
| `src/ices_format.h` | Same 64-byte ICESLOG1 header as the Portenta |
| `tools/icesense_usb.py` | Desktop console: start, stop, save `session.bin` |
| `tools/session_to_csv.py` | `session.bin` to CSV, LSM6DS3 gyro scale |
| `tools/requirements.txt` | pyserial |

### `docs/`

| Path | What it does |
| --- | --- |
| `IceSense/` | Design notes and plans |
| `projectRequirements/` | Course brief |
| `portentaH7/portenta/` | Portenta datasheet and full pinout |
| `portentaH7/gyroMPU6886/` | M5Stack MPU6886 datasheet and Grove pinout |
| `portentaH7/PortentaH7.step` | Board model |
| `n33/n33_datasheet/` | Nano 33 IoT, LSM6DS3, NINA, SAMD21 |
| `n33/n33_cad/` | Mechanical model |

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

From `code/h7`, with the board on USB:

```bash
pio run -e portenta_h7_m7 -t upload
pio device monitor -b 115200
```

The M7 starts an access point. Join it from a phone, then open the page:

- SSID `IceSense`, password `icesense`
- page at `http://192.168.4.1`

The page sets the rate, starts and stops the log, and downloads or deletes `/user/session.bin`. The monitor prints `WHO_AM_I`, the access-point address, and sample counts. Close it before another program opens the same serial port.

Convert a downloaded log (Portenta scale):

```bash
python3 tools/session_to_csv.py session.bin -o session.csv
```

If the IMU does not answer, the firmware switches to synthetic USB input. In another terminal, after upload:

```bash
python3 tools/inject_synth.py
```

Press Avvia on the phone. The script sends 240 samples and checks the CRC printed on stop.

From the repo root, the same Portenta conversion opens in a window:

```bash
python3 log/bin_to_csv_converter.py
```

## Nano 33 IoT

From `code/n33`. Install the console dependency once, then flash:

```bash
python3 -m pip install -r tools/requirements.txt
pio run -e nano_33_iot -t upload
python3 tools/icesense_usb.py
```

The window lists the serial port (on macOS, `cu.usbmodem…`), shows gyro and accel preview, and writes `session.bin` next to the script when you save. Bluetooth and Wi-Fi stay off. Leave PlatformIO's serial monitor closed: the console owns the USB port.

Convert that file with the Nano scale (70 mdps per gyro LSB):

```bash
python3 tools/session_to_csv.py session.bin -o session.csv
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
