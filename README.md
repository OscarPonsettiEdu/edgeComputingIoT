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

`firstRealLog/` is the real dataset. Sessions 1 and 2 are the first captures (`session.bin`, the CSV, and a plot). Session 3 is the one that works through the on-ice checklist in `docs/IceSense/logTask/checklist_pista.pdf`: still, slow and clean edge, strokes, toe stops and toe picks that are not jumps, the mid-session stop, upright and low spins, loop, toe loop, waltz, salchow, and the repeated series. The nine logs are named in `session3/sequenza.txt`; the last two are extra spins. `Analysis/analysis.ipynb` is the measure-by-measure analysis of that session, checked against the matching videos. The videos stay in `videoPattinaggio/` on the machine that filmed them and are not in git.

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

## App test session

The training app is `code/app`. Two firmwares share the same metrics. `usb` is the hardware-in-the-loop test on the desk: the Portenta has no MPU, the computer replays a log from `log/` over USB, and the board computes the report as it would on the ice. `imu` is the on-ice firmware: the M4 reads the MPU-6886 and the Wi-Fi turns off during training.

PlatformIO is the same install as above. The sender also needs pyserial (`pip3 install pyserial`). Every command below runs from `code/app`.

### Hardware in the loop

This mode needs only the computer and the Portenta on USB. No sensor, no phone.

1. Plug the Portenta in over USB.
2. Flash the USB firmware. This is needed once, and again after changing the firmware or after an `imu` flash:

   ```bash
   python3 tools/inject_real_data.py flash usb
   ```

3. Wait until the LED breathes green. The board is ready.
4. Start the sender:

   ```bash
   python3 tools/inject_real_data.py
   ```

5. Pick a folder under `log/`, then a file. `0` sends every file in the folder, one after the other.

The script does the rest. Before each file it starts a new training on the board over USB, the same as pressing **Start training** or **New training session** on the page. It then streams the samples in real time, 500 samples per second, so a 100 s log takes 100 s. Logs recorded at 1000 Hz are decimated to 500 Hz first. While the bytes arrive, the LED blinks red. At the end of the file the board closes the training and sends the report back.

For each file the terminal prints:

- jump, spin, fall and pause count, active and still time
- one line per jump: time and case, then flight and height for case A, or how long the instrumented skate was off the ice for case B
- one line per fall and one per pause
- the path of the saved report
- for the session 3 files, whether the case of every jump, the spin count, the fall count and, where the checklist has a still step, the pause count match `tools/session3.json`, which holds what the videos show

```text
Mando session10+2loop+salcokw.bin
Fine invio.
Report: salti=4 trottole=0 cadute=0 pause=0 attivo=106.0 s fermo=0.0 s
   71.0 s  caso A  volo 0.34 s  14 cm
   78.4 s  caso A  volo 0.33 s  14 cm
   88.8 s  caso B  pattino in aria 1.40 s, volo non misurabile
   97.6 s  caso B  pattino in aria 1.40 s, volo non misurabile
Salvato tools/reports/firstRealLog/session3/session10+2loop+salcokw.json
Coincide con session3.json.
```

The full report, the same JSON the page shows, is saved under `tools/reports/` with the same path as the log under `log/`. A file sent again overwrites its report.

The Wi-Fi stays on in this mode. The page at `http://192.168.4.1` (network `IceSense`, password `icesense`) shows the live metrics during the replay, but it is not needed.

**If something goes wrong**

| What you see | What to do |
| --- | --- |
| `Nessuna Portenta sulla USB.` | The board is not on USB. Plug it in, wait for the green LED, run again. |
| `La scheda era ancora in training. La chiudo e riparto.` | Nothing. A previous send was stopped halfway, or Start was pressed on the page. The script closes that training and goes on. |
| `La scheda non ha confermato lo start training sulla USB.` | The board runs an old firmware or the `imu` one. Flash again with `flash usb`. |
| `La scheda non ha risposto sulla USB. Guarda la pagina.` | The report did not come back in 20 s. The page still has it. Press the reset button and send the file again. |
| The upload fails while flashing | The sender is still holding the port. Close it with Ctrl-C and flash again. |

**USB protocol**

The sender and the M7 exchange these messages. All numbers are little-endian.

| Direction | Bytes | Meaning |
| --- | --- | --- |
| computer → board | `ICESNEW\n` | Start a new training. Read only outside a training. |
| board → computer | `TRAINING\n` | The training has started. |
| computer → board | `ICESUSB\n` | Start of the sample stream. |
| computer → board | `S`, uint16 count, count × 12 bytes | A block of at most 250 samples, int16 `ax ay az gx gy gz` as in `ICESLOG1`. |
| computer → board | `E` | End of the file. The board closes the training. |
| board → computer | `REPORT\n`, JSON, `\nEND\n` | The final report. |

In this mode only `E` closes the training. The three toe taps still count: once they are detected, the board stops feeding the metrics and ignores the rest of the file, as it would on the ice.

### On the ice

For a session with the sensor on D11 and D12:

```bash
python3 tools/inject_real_data.py flash imu
```

Add `raw` to either flash command to keep the raw log for that flash only (`flash usb raw`, `flash imu raw`).

When the upload finishes, join the access point from the phone:

- SSID `IceSense`, password `icesense`
- page at `http://192.168.4.1`

Press **Start training** on the page. The Wi-Fi turns off. Three toe taps end the training and bring the page back with the results. The cycle is described in `code/app/README.md`.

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
