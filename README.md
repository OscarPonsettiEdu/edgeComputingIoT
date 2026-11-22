# edgeComputingIoT

Group project 2026-2027 IoT. IceSense measures a figure skating training with an MPU-6886 on the skate and a Portenta H7. The training app (`code/app`) computes jumps, spins, falls, strides and pauses on the board, and serves the results to the phone over the board's own Wi-Fi. Three toe taps on the ice start the training, and three more end it. `code/logger` is the earlier firmware that only recorded the raw samples. It was used to capture the logs in `log/`.

## Layout

The repo has three top-level folders. Firmware for the Portenta is in `code`: `code/app` is the training app, `code/logger` the raw logger. Documents sit in `docs`, next to the board they describe. `log/` holds sessions already captured, with their notes.

```mermaid
flowchart TD
  repo[edgeComputingIoT]
  repo --> code[code]
  repo --> docs[docs]
  repo --> log[log]
  code --> app["app · training firmware"]
  code --> logger["logger · raw logger"]
  docs --> ice[IceSense]
  docs --> req[projectRequirements]
  docs --> dph7[portentaH7]
  docs --> n33[n33]
  log --> conv[bin_to_csv_converter.py]
  log --> synth[synthetic_test]
  log --> mpu[mpu_test]
  log --> real[firstRealLog]
```

The log is a little-endian `ICESLOG1` file: a 64-byte header, then int16 samples `ax ay az gx gy gz`.

### `code/app` — training firmware

Four PlatformIO environments: `portenta_h7_m4` and `portenta_h7_m7` with the sensor, and `portenta_h7_m4_usb` and `portenta_h7_m7_usb` for the hardware-in-the-loop test, where the samples come from the computer. How the app works is in `code/app/README.md`. How to flash it and use the scripts is in *App test session* below.

| Path | What it does |
| --- | --- |
| `platformio.ini` | The four environments, and the live, USB and raw-log flags |
| `src/m4/` | M4: MPU-6886 at 500 Hz, toe taps, sample ring to the M7 |
| `src/m7/` | M7: Wi-Fi and page, metrics, report on the QSPI flash, USB input |
| `src/common/shared.h` | Memory the two cores share |
| `lib/icesense_metrics/` | The metrics engine: pauses, strides, spins, jumps, falls |
| `lib/icesense_tap/` | The three toe taps detector |
| `tools/inject_real_data.py` | Flashes the board. Replays logs over USB and checks the reports. |
| `tools/stream_imu.py` | Plays a log as the sensor, for the test with the phone |
| `tools/check_taps.py`, `tools/tap_check.cpp`, `tools/training_sim.cpp` | Runs the tap detector and the metrics on every log, on the computer, and checks the start and end by taps |
| `tools/session3.json` | What the session 3 videos show, to check the metrics |
| `tools/reports/` | The reports the board sent back, one per log |

### `code/logger` — raw logger

The firmware that recorded `session.bin` before the app existed. It has two PlatformIO environments: `portenta_h7_m7` is the Wi-Fi and the phone page, and `portenta_h7_m4` owns the sensor and the QSPI log. `ICESENSE_SYNTHETIC` in `platformio.ini` selects the M4 source: `1` fills a RAM FIFO, `0` reads the MPU-6886.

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
| `IceSense/piano_progetto_portenta_h7.tex` | The seven training metrics and how they are measured (Italian) |
| `IceSense/logTask/checklist_pista.tex` | The on-ice checklist that session 3 follows |
| `IceSense/sessione_campo.md` | What to do before and during a session on the ice (Italian) |
| `projectRequirements/` | Course brief |
| `portentaH7/portenta/` | Portenta datasheet, full pinout, CAD model |
| `portentaH7/gyroMPU6886/` | M5Stack MPU6886 datasheet, Grove pinout, CAD models |
| `n33/` | Arduino Nano 33 IoT datasheets and CAD, from an earlier USB logger that is not part of this setup |

### `log/`

| Path | What it does |
| --- | --- |
| `bin_to_csv_converter.py` | Window over the Portenta converter |
| `synthetic_test/` | Sample `session.bin` files and CSVs from the synthetic firmware |
| `mpu_test/` | First CSVs read from the MPU-6886 |
| `firstRealLog/` | First on-ice recordings and the analysis notebook |

`firstRealLog/` is the real dataset. Sessions 1 and 2 are the first captures: the `.bin`, the CSV, a plot, and `sessionRecup.txt`, which lists the jumps and spins seen on video with their timestamps. Session 3 works through the on-ice checklist in `docs/IceSense/logTask/checklist_pista.pdf`:

- still, a slow and clean edge, strokes
- toe stops and toe picks that are not jumps
- the mid-session stop
- upright and low spins
- loop, toe loop, waltz and salchow, and the repeated series

Its nine logs are named in `session3/sequenza.txt`, and the last two are extra spins. `session3/sessionRecup.txt` has the video timestamps. `session3/session 1-2.bin` opens with the three toe taps at 36.1-37.1 s, confirmed on video, and is the reference for the tap detector. `Analysis/analysis.ipynb` is the measure-by-measure analysis of session 3, checked against the matching videos. The videos stay in `videoPattinaggio/` on the machine that filmed them and are not in git.

## Portenta H7

High-density connector pinout. I2C0 is on J1: SDA is PH8 (J1-44), SCL is PH7 (J1-46).

![Portenta H7 pinout](docs/portentaH7/portenta/pinout.png)

The MPU6886 is the M5Stack Grove unit. Port A is I2C, left to right: SCL, SDA, 5V, GND.

![MPU6886 Grove pinout](docs/portentaH7/gyroMPU6886/pinout.png)

### Flash the raw logger

This section is about `code/logger`. The app is flashed with `inject_real_data.py`: see *App test session*.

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

The training app is `code/app`. There are two firmwares, and both compute the same metrics:

- **`usb`, hardware in the loop (HITL).** This is the desk test. The Portenta has no sensor, and the computer plays a log from `log/` over USB in place of the MPU-6886. The board computes the report as it would on the ice.
- **`imu`, on the ice.** The M4 reads the MPU-6886.

Both are the *live* build (`ICESENSE_LIVE=1` in `platformio.ini`, the default). The Wi-Fi stays on during the training, and the page at `http://192.168.4.1` follows the metrics as they come. Three toe taps or **Stop training** on the page end the training.

### How a training starts and ends: three toe taps

The skater wears the board inside a sealed box, so the start is a gesture. Press **Start training** on the phone. The board then waits, and nothing reaches the metrics yet. On the ice, the skater stands still and taps the toe pick three times. Half a second after the third tap, the training starts. The walk to the ice is never in the report.

On the phone the page shows **Waiting for taps** until then. When the taps are recognised, the phone beeps, says *"Start training signal received"* and vibrates, and the timer starts. For the announcement to work:

- The touch on Start training is what unlocks the sound. Browsers play no sound before the page has been touched.
- The page must stay open, with the screen on. A locked phone or a page in the background stops the JavaScript, and nothing plays.
- iPhones cannot vibrate from a web page, so they only beep and speak. A phone in silent mode may not speak.

To finish, the skater stands still and taps three times again. Half a second after the third tap the board closes the report, and the phone beeps, says *"Stop training signal received"* and vibrates. **Stop training** on the page still works too. The taps that end a training are not counted in it: the stride the first tap can confirm is taken out of the report. Only a training that started with the taps ends with them. A replay started by `inject_real_data.py` ends only at the end of the file.

The detector is in `code/app/lib/icesense_tap`. The rules it uses are in `code/app/README.md` (section *Toe taps*).

### Setup

The PlatformIO install is the same as above. The scripts also need pyserial:

```bash
pip3 install pyserial
```

Every command below runs from `code/app`.

### The scripts in `code/app/tools`

| Script | What it is for | Board needed |
| --- | --- | --- |
| `inject_real_data.py` | Flashes the board. Replays logs and checks the metrics: it starts each training itself, at the first sample of the log. | yes, `usb` firmware |
| `stream_imu.py` | Plays a log as if it were the sensor, to test the real flow: Start on the phone, three toe taps, announcement, Stop on the phone. | yes, `usb` firmware |
| `check_taps.py` | Runs the tap detector and the metrics on the computer, on every log. Checks it finds exactly the known taps, that nothing in the skating ends a training, and that real taps end it without changing the report. | no |
| `session3.json` | What the session 3 videos show, used to check the metrics | – |
| `reports/` | The reports the board sends back, one per log | – |

**Which script to use.** A log without the three toe taps, which is most of them, goes through `inject_real_data.py`. It starts the training itself, at the first sample, so no tap and no phone are needed. `stream_imu.py` never starts the training: Start on the phone does, and then the taps in the log must arrive. Use it only for a log with taps, such as `session3/session 1-2.bin`.

### 1. Flash the board

Plug the Portenta in over USB, then:

```bash
python3 tools/inject_real_data.py flash usb     # HITL, no sensor
python3 tools/inject_real_data.py flash imu     # on the ice, MPU-6886 on D11 and D12
```

Flash again after any firmware change, and when switching between `usb` and `imu`. A flash also reboots the board. Add `raw` to keep the raw log for that flash only (`flash usb raw`, `flash imu raw`).

After the reboot the access point is back. Join it from the phone again:

- SSID `IceSense`, password `icesense`
- page at `http://192.168.4.1`

With the `usb` firmware the LED breathes green while the board waits, and blinks red while samples arrive.

### 2. Replay logs and check the metrics: `inject_real_data.py`

Use this to measure the metrics on any log, also the many logs that have no toe taps. The phone is not needed.

```bash
python3 tools/inject_real_data.py
```

1. Pick a folder under `log/`, then a file. `0` sends every file in the folder, one after the other.
2. Before each file, the script starts a new training on the board over USB (`ICESNEW`). The metrics start at the first sample of the log: the script does **not** wait for toe taps.
3. It streams the samples in real time, 500 per second, so a 100 s log takes 100 s. Logs recorded at 1000 Hz are decimated to 500 Hz first.
4. At the end of the file it closes the training (`E`), and the board sends the report back.

For each file the terminal prints:

- the jump, spin, fall and pause counts, and the active and still time
- one line per jump: time and case, then flight and height for case A, or how long the instrumented skate was off the ice for case B
- one line per fall and one per pause
- the path of the saved report
- for the session 3 files, whether the case of every jump, the spin count, the fall count and, where the checklist has a still step, the pause count match `tools/session3.json`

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

The full report, the same JSON the page shows, is saved under `tools/reports/` with the same path as the log under `log/`. Sending a file again overwrites its report. To print a saved report: `python3 tools/inject_real_data.py report <file.json>`.

### 3. Test the real flow with the phone: `stream_imu.py`

Use this to try the board the way the skater will use it. The script only plays the sensor data. It does **not** start the training: Start training on the phone does.

The reference log is `log/firstRealLog/session3/session 1-2.bin`. It holds three toe taps confirmed on video, at 36.1, 36.7 and 37.1 s.

```bash
python3 tools/stream_imu.py "../../log/firstRealLog/session3/session 1-2.bin" --da 35
```

1. The script prints `Premi Start training sul telefono. Aspetto...`.
2. Open the page on the phone and press **Start training**. The page shows **Waiting for taps**, and the script prints `Start ricevuto`.
3. The script streams the log in real time, starting at the second given with `--da`.
4. About a second later the taps arrive. The phone beeps, speaks and vibrates, and the timer starts.
5. Three more toe taps in the stream end the training. The board sends the report, the phone says *"Stop training signal received"*, and the script stops sending, then prints and saves the report as `inject_real_data.py` does. No log has taps at its end, so add `--tap-fine` to append real ones.
6. Without taps at the end, the script keeps the stream open at the end of the log, like a sensor that is still on. Press **Stop training** on the phone to close the report.

Options:

| Option | What it does |
| --- | --- |
| *(no file)* | Asks for the folder and the file, like `inject_real_data.py`. |
| `--da S` | Starts the log at second `S`. On the ice the skater taps a moment after Start, so skip the part of the log before the taps. The detector wants half a second of log before the first tap: for `session 1-2.bin` use `--da 35`. |
| `--tap-fine` | Appends the real taps of `session 1-2.bin` (35.5-37.9 s: calm, three taps, calm) after the log, so the training ends by taps as on the ice. |
| `--close` | Closes the training at the end of the log, without waiting for Stop on the phone. |

The full test of start and end by taps, with the phone:

```bash
python3 tools/stream_imu.py "../../log/firstRealLog/session3/session 1-2.bin" --da 35 --tap-fine
```

If the board is still inside a training when the script starts, for example after a stream stopped with Ctrl-C, the script closes it first (`La scheda era ancora in training: la chiudo.`). Then it waits for a new Start.

Without taps in the log the training never starts: the page stays on **Waiting for taps**. That is the expected behaviour. Press **Cancel** on the page and stop the script with Ctrl-C. For those logs use `inject_real_data.py`.

### 4. Check the taps without the board: `check_taps.py`

```bash
python3 tools/check_taps.py
```

The script compiles `lib/icesense_tap` and `lib/icesense_metrics` on the computer (it needs `c++`, which comes with the Xcode command line tools) and runs them on the logs under `log/`, at 500 Hz, the way the board does.

1. **Detector.** The reference is the start of `session3/"session 1-2.bin"`, third tap at 37.14 s. The detector must also find the taps at 11.60 s of session 1 and at 34.86 s of session 2, and nothing in the other logs: no jump, spin, push, fall or toe stop may pass as three taps.
2. **End with the taps.**
   - **A.** Every real log is played as one training with the end by taps on. For the three logs that open with taps, the training starts after them. The end must never fire.
   - **B.** The same 11 trainings, each with one of the three real tap sequences appended (33 cases). The end must fire on the appended taps, and the report must be the same as without them: no extra jump, spin, fall, pause or stride.

```text
1. Rilevatore: ogni sequenza di 3 tap in ogni log
  ok  RIF firstRealLog/session3/session 1-2.bin: 37.13 s
  ...
2. Fine allenamento con i tap
  ok  A firstRealLog/session3/session6.bin: nessuna fine falsa
  ok     B + tap session1: fine sui tap, report uguale
  ...
Tutto come atteso.
```

Run it after every change to the detector or to the metrics. It exits with code 1 when a check fails.

### If something goes wrong

| What you see | What to do |
| --- | --- |
| `Nessuna Portenta sulla USB.` | The board is not on USB. Plug it in, wait for the green LED, run again. |
| `La scheda era ancora in training. La chiudo e riparto.` | Nothing. A previous send was stopped halfway, or Start was pressed on the page. `inject_real_data.py` closes that training and goes on. |
| `La scheda non ha confermato lo start training sulla USB.` | The board runs an old firmware or the `imu` one. Flash again with `flash usb`. |
| `La scheda non ha risposto sulla USB. Guarda la pagina.` | The report did not come back in 20 s. The page still has it. Press the reset button and send the file again. |
| `stream_imu.py` stays on `Aspetto...` | Start training has not been pressed, or the phone is not on the `IceSense` network. |
| The page stays on **Waiting for taps** | The log has no taps, or `--da` starts too close to the first tap (less than half a second before it). |
| The taps are recognised but the phone is silent | Press Start training on the page itself: that touch unlocks the sound. Keep the screen on, the page open and the phone out of silent mode. |
| The upload fails while flashing | A script is still holding the port. Close it with Ctrl-C and flash again. |

### USB protocol

The scripts and the M7 exchange these messages. All numbers are little-endian.

| Direction | Bytes | Meaning |
| --- | --- | --- |
| computer → board | `ICESNEW\n` | Starts a new training at once, with no taps. Read only outside a training. Used by `inject_real_data.py`. |
| computer → board | `ICESTAP\n` | Starts a new training that waits for three toe taps in the stream. Read only outside a training. No script uses it: `stream_imu.py` leaves the start to the page. |
| computer → board | `ICESGET\n` | Prints `FLASH …` and the report the board holds. Read only outside a training. `stream_imu.py` uses it to see whether a training is open. |
| board → computer | `TRAINING\n` | A training has started, from USB or from Start on the page. |
| computer → board | `ICESUSB\n` | Start of the sample stream. |
| computer → board | `S`, uint16 count, count × 12 bytes | A block of at most 250 samples, int16 `ax ay az gx gy gz` as in `ICESLOG1`. |
| computer → board | `E` | End of the stream. The board closes the training. |
| board → computer | `REPORT\n`, JSON, `\nEND\n` | The final report. Also sent when three toe taps or Stop training on the page end the training. |

A training started from the page (or with `ICESTAP`) waits for the toe taps, as on the ice, and three more taps end it. A training started with `ICESNEW` does neither: only `E` or Stop on the page end it.

### On the ice

```bash
python3 tools/inject_real_data.py flash imu
```

1. Join `IceSense` from the phone and open `http://192.168.4.1`.
2. Press **Start training**. The page shows **Waiting for taps**.
3. On the ice, stand still and tap the toe pick three times. The phone announces the start.
4. Skate. The page follows the metrics live.
5. To finish, stand still and tap three times again: the phone says *"Stop training signal received"*. **Stop training** on the page works too. The report stays on the board until the next training.

`ICESENSE_LIVE=0` builds the product version instead. There the Wi-Fi turns off on the ice, and the toe taps are the only way to end the training. The cycle is described in `code/app/README.md`.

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
