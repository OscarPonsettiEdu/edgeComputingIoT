# IceSense

IceSense measures a figure skating training session using an MPU-6886 IMU strapped to one skate and an Arduino Portenta H7. The board itself computes the jumps, spins, falls, strides and pauses, and serves the results to a phone over its own Wi-Fi. Three toe taps on the ice start a training session, and three more end it.

https://github.com/user-attachments/assets/9a811e01-518a-47c3-b747-f72a7eb947ae

The video: assembly of the box, the skate on the ice and the phone app (104 s). The full 1080p file is [`IceSense_final_video.mp4`](presentation/finalCadModel/IceSense_final_video.mp4).

| Folder | Contents |
| --- | --- |
| [`code/`](code) | Firmware for the board, the engine that computes the metrics, the phone page and test tools ([tree below](#code)) |
| [`log/`](log) | Raw IMU logs recorded on the ice, with the notes of each session |
| [`presentation/`](presentation) | CAD of the box, the animation and, for every logged session, a report with videos of the app |
| [`docs/`](docs) | Datasheets, pinouts and CAD of the board and sensor, course requirements, app screenshots |
| [`OscarVideoAnalyzer/`](OscarVideoAnalyzer) | Tool that labels a skating video, used to check the metrics |

## Hardware

| Part | Role |
| --- | --- |
| Arduino Portenta H7 (STM32H747) | The Cortex-M4 (240 MHz) samples the IMU and detects the toe taps. The Cortex-M7 (480 MHz) runs the metrics engine, the Wi-Fi access point and the web page. Reports are stored in the QSPI flash |
| M5Stack MPU-6886 (Grove) | 6-axis IMU sampled at 500 Hz. Accelerometer ±16 g (218 Hz bandwidth), gyroscope ±2000 dps (176 Hz bandwidth) |
| 3.7 V 600 mAh LiPo | Power |
| 3D-printed box + strap | Holds everything on the skate |

The box goes on the **left skate**: for a skater who turns clockwise, that is the landing foot. Mount the sensor in the same position and orientation every time.

**Wiring:** the MPU-6886 is on I2C0, SDA on PH8 (J1-44) and SCL on PH7 (J1-46). Grove port A, left to right: SCL, SDA, 5V, GND.

```mermaid
flowchart LR
  IMU[MPU-6886<br/>500 Hz] -- I2C --> M4[Cortex-M4<br/>sampling, toe taps]
  M4 -- shared RAM --> M7[Cortex-M7<br/>metrics engine]
  M7 --> F[(QSPI flash<br/>report, raw log)]
  M7 -- Wi-Fi AP IceSense --> P[Phone page<br/>192.168.4.1]
```

**The real product:** on the ice, the lid with the USB port, and inside: Portenta H7, MPU-6886, LiPo battery.

<p align="center">
<img src="presentation/realProduct/readme/real4.jpg" width="24%" alt="IceSense on the ice">
<img src="presentation/realProduct/readme/real2.jpg" width="24%" alt="Lid with the USB port">
<img src="presentation/realProduct/readme/real1.jpg" width="24%" alt="Inside the box, from above">
<img src="presentation/realProduct/readme/real3.jpg" width="24%" alt="Inside the box">
</p>

**The CAD model** and the app:

<p align="center">
<img src="presentation/finalCadModel/cad_box.png" width="59%" alt="CAD of the box on the skate">
<img src="docs/AppPreview/lockscreen.png" width="32%" alt="IceSense">
</p>

**The phone page after a training** (session 2, 7 min 12 s), one card at a time:

<p align="center">
<img src="docs/AppPreview/app-scoreboard.png" width="45%" alt="Scoreboard">
<img src="docs/AppPreview/app-every-jump.png" width="45%" alt="Every jump">
</p>

<p align="center">
<img src="docs/AppPreview/app-jumps.png" width="45%" alt="Jumps by type">
<img src="docs/AppPreview/app-spins.png" width="45%" alt="Spins">
</p>

<p align="center">
<img src="docs/AppPreview/app-session.png" width="45%" alt="Session timeline">
<img src="docs/AppPreview/app-strides.png" width="45%" alt="Strides">
</p>

<p align="center">
<img src="docs/AppPreview/app-height.png" width="45%" alt="Height over time">
<img src="docs/AppPreview/app-turns.png" width="45%" alt="Turns per jump">
</p>

<p align="center">
<img src="docs/AppPreview/app-best.png" width="45%" alt="Best of the training">
<img src="docs/AppPreview/app-moving.png" width="45%" alt="Moving and still">
</p>

<details>
<summary>Pinouts of the Portenta H7 and the MPU-6886</summary>

<p align="center">
<img src="docs/portentaH7/portenta/pinout.png" width="49%" alt="Portenta H7 pinout">
<img src="docs/portentaH7/gyroMPU6886/pinout.png" width="49%" alt="MPU-6886 Grove pinout">
</p>

Datasheets and CAD are in [`docs/portentaH7/`](docs/portentaH7).
</details>

### Presentation material

- [`presentation/realProduct/`](presentation/realProduct): photos of the box as built (`readme/` holds the cropped copies used above).
- [`presentation/finalCadModel/`](presentation/finalCadModel):
  - `skate.stl`: the skate.
  - `IceSense_final_video.mp4`: the full video.
  - `cad.png` (8K render) and `cad_box.png` (the one above).
  - The CAD of the box and the Blender scene are not public.
- [`presentation/logFInalFixVersion/`](presentation/logFInalFixVersion): one folder for each of the 17 logged sessions, named after its skating video. Each folder holds:
  - `report.json`: the final engine's report;
  - `app_phone.mp4` and `app_desktop.mp4`: the web app, recorded while it updates live on that log;
  - `note.txt`: when each event happens and when it appears in the app, aligned with the skating video.

  The summary table and how to regenerate the files are in [`session_reports_and_app_videos.md`](presentation/logFInalFixVersion/session_reports_and_app_videos.md). The skating videos themselves stay local because of their size.

## Flash and test

You need to install PlatformIO and pyserial once:

```bash
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
pip3 install pyserial
```

Plug the Portenta in over USB, then work from `code/app`. The same firmware builds in two ways. They differ only in where the samples come from: the engine, the report and the page are the same.

### 1. Hardware in the loop (`usb`)

The computer plays a real log from `log/` to the board over USB, as if it were the sensor. The board computes everything at 500 Hz, exactly as it does on the ice.

```bash
python3 tools/inject_real_data.py flash usb            # flash the HITL firmware, Wi-Fi on and page live
python3 tools/inject_real_data.py flash usb wifi-off   # same, product cycle: Wi-Fi off during the training
python3 tools/inject_real_data.py                      # pick a log (or a whole folder): each one is a training, the report comes back
python3 tools/stream_imu.py "../../log/RealLogs/TestSession1/session3/session 1-2.bin" --from 35
python3 tools/stream_imu.py "../../log/RealLogs/TestSession1/session3/session 1-2.bin" --from 35 --tap-end
```

- **`inject_real_data.py`** starts each training itself, so it replays any log, with or without taps. It prints the report and compares it with the reference events, where there are any (`tools/session3.json`).
- **`stream_imu.py`** behaves like the sensor and nothing more. You press **Start training** on the phone, and the toe taps inside the log start the training. With `--tap-end`, three real taps appended at the end close it.

### 2. Real sensor (`imu`)

```bash
python3 tools/inject_real_data.py flash imu                # on the ice, with the MPU-6886, page live
python3 tools/inject_real_data.py flash imu raw            # same, and also keeps the raw 500 Hz log
python3 tools/inject_real_data.py flash imu wifi-off       # product cycle: Wi-Fi off on the ice, back on with the results
python3 tools/inject_real_data.py flash imu raw wifi-off   # product cycle, with the raw log
```

On the ice:

1. Join the `IceSense` Wi-Fi (password `icesense`), open `http://192.168.4.1` and press **Start training**.
2. Tap the toe pick on the ice three times, about half a second apart. The phone beeps and says "Start training signal received" (with `wifi-off` the Wi-Fi is already off: no beep).
3. Skate. To finish, tap three times again or press **Stop training** (with `wifi-off` only the taps; then join `IceSense` again).
4. Download the report as JSON and, with `raw`, the raw log, which can then be replayed in HITL.

Two options work in both builds, alone or together (`flash usb raw wifi-off`):

- **`raw`** keeps `session.bin`, so replaying it gives the same report.
- **`wifi-off`** flashes the product cycle. **Start training** turns the Wi-Fi off, the training runs with the radio off, and the end turns it back on with the results: three toe taps, or the end of the stream in HITL. Without it, the Wi-Fi stays on and the page follows the training live, with a **Stop training** button.

`build` in place of `flash` compiles the same firmware without uploading it. Every check in this README was run first on the computer: `tools/check_taps.py` builds the same engine with clang and runs it on every log. Then it was run on the board through HITL, and the board matched the computer field by field. Details are in [`code/app/README.md`](code/app/README.md).

## What is measured

One IMU on the left skate is enough, because three physical facts carry the information:

- a blade sliding on the ice **rattles**, a blade in the air is silent: on the ice or in the air;
- at rest the accelerometer measures only **gravity**: how the skate is tilted;
- the gyroscope measures **rotation**: spins, jumps, still or moving.

| Metric | In one line |
| --- | --- |
| Active and still time | 2 s windows with no impacts and no rotation are still; 10 s of them make a pause |
| Strides | contact ≥ 0.5 s, then the skate in the air with the leg swinging, then set down |
| Spins | rotation above 415 °/s for 1 s; turns, rpm, upright or sit from the tilt of the free foot |
| Jumps | a sharp landing after the skate was in the air and the body turned; the airtime and the rotation give loop, toe loop, waltz or salchow |
| Flight and height | loop and toe loop: $h = g\ t^2/8$, about 11 cm for a 0.30 s flight |
| Falls | a hard impact, then the skate lying on its side |
| Toe taps | three regular taps of the toe pick start and end the training |

How each one works, with the formulas and examples from the real logs: **[`code/app/metrics_explanation.md`](code/app/metrics_explanation.md)**.

![One real example per metric](code/app/figures/overview.png)

## Code

```text
code/
├── app/                            training firmware (the one in use)
│   ├── metrics_explanation.md      how every metric works: formulas, figures, accuracy
│   ├── figures/                    figures of metrics_explanation.md, from the real logs
│   ├── platformio.ini              M7 and M4 builds, sensor (imu) or USB (HITL)
│   ├── lib/
│   │   ├── icesense_metrics/       metrics engine, plain C++, same code on the board and the computer
│   │   │   ├── include/icesense/   config.h (every threshold), engine.h, biquad.h
│   │   │   └── src/engine.cpp      activity, strides, spins, jumps, falls, report
│   │   └── icesense_tap/           three-toe-tap detector (start / end of the training)
│   ├── src/
│   │   ├── common/shared.h         M4 ↔ M7 command, status and sample ring in SRAM4
│   │   ├── m4/                     main.cpp (500 Hz sampling, taps), mpu6886.cpp/.h (I2C driver)
│   │   └── m7/                     main.cpp (engine loop), wifi_ctl (access point), control_http (HTTP API),
│   │                               page (serves the page), report_store (report on QSPI flash),
│   │                               raw_log (raw 500 Hz log), usb_source (samples from the computer in HITL)
│   ├── web/                        phone page: index.html, style.css, app.js, sample_report.json
│   └── tools/
│       ├── inject_real_data.py     flash usb|imu [raw] [wifi-off]; replay logs to the board (HITL) and read the report
│       ├── stream_imu.py           play a log as the sensor, started by Start + taps
│       ├── check_taps.py           build engine + tap detector with clang, run them on every log
│       ├── training_sim.cpp        one training as on the board, on the computer
│       ├── tap_check.cpp           tap detector on one log
│       ├── check_raw.py            check a raw log downloaded from the board
│       ├── web_preview.py          serve the page locally with a report, no board needed
│       ├── build_page.py           inline web/ into src/m7/page_data.h before every build
│       ├── readme_figures.py       draw figures/ from the logs (icesense_signals.py: engine filters in numpy)
│       └── session3.json           reference jumps and spins of session 3, from video
└── logger/                         first firmware: only records the raw IMU log (session.bin)
    ├── platformio.ini
    ├── src/                        M7 page and Wi-Fi, M4 sampling, QSPI session log
    └── tools/                      flash.py, inject_synth.py, session_to_csv.py
```

## Oscar Video Analyzer

This tool finds the spins, the jump candidates and the pauses in a skating video, and listens for the element names said near the phone. You review each point in the browser, mark the takeoff and landing frame by frame, and export a recap. It was used to label the skating videos of the test sessions.

<img src="OscarVideoAnalyzer/docs/review.png" width="100%" alt="Oscar Video Analyzer: reviewing a jump frame by frame">

```bash
brew install python@3.13 ffmpeg      # once
./OscarVideoAnalyzer/run.command     # first start installs what it needs (about 1 GB)
```

More in [`OscarVideoAnalyzer/README.md`](OscarVideoAnalyzer/README.md).

## Current limitations

- **One skate only.** The box sees the left foot. Pushes and takeoffs from the right foot leave no trace, so the strides are those of one foot, and case B jumps (salchow, waltz) have no height.
- **Four jumps.** Loop, toe loop, waltz and salchow are told apart. Flip, lutz and axel are not classified.
- **Hand-set thresholds.** Every rule is a threshold tuned on 17 annotated logs of one clockwise skater. They hold on those logs (see [accuracy](code/app/metrics_explanation.md#8-accuracy)), but have not been tried on other skaters.
- **Known misses.** Walking on the toe picks counts as strides. A fall where the skater is up within a second is missed. Turns per jump and height over the training are still experimental. Landing quality was dropped.
- **Battery and cold.** An old 600 mAh LiPo lasts about 4 hours of training. Temperature is the weak point: the box sits just above the ice, a LiPo loses capacity and voltage in the cold, and it must not be charged below 0 °C. On a cold rink the time drops, and a cold battery can shut the board down earlier than expected.
- **Not run on the ice yet.** The `wifi-off` product cycle compiles, but has not been tried on the ice.

## Future work

- **A second box on the right skate.** With both feet seen, every jump has a takeoff foot and a height, the strides of both feet are counted, and edge jumps can be told from toe jumps (flip, lutz). The two boxes need a shared clock: one acts as the master and sends its sample counter to the other.
- **Neural networks in place of the thresholds.** The IMU windows around each event, labelled with Oscar Video Analyzer, become a training set. A small network, such as a 1D CNN on the six axes of both boxes, would learn the jump types and spin positions instead of hand-set rules, and run on the M7 with TensorFlow Lite Micro. This needs many more labelled sessions and more skaters. The threshold engine stays as the baseline to compare against.
- **Battery and box.** Measure the battery life on the ice, insulate the battery from the cold, and power the radio down between trainings.

## Project work

IceSense is a student project for the course *Edge Computing in the IoT* at Università della Svizzera italiana (USI), Autumn Semester 2026. It is not a commercial product.

The USI logo, the coat of arms of Lugano and the sponsor boards of the rink appear in the video and in the screenshots only as part of the rink scenery. They do not mean that USI, the City of Lugano or the sponsors endorse or sponsor the project.

## License

All rights reserved. The repository can be viewed for the evaluation of the course, but nothing in it may be copied, modified or reused without the author's written permission. See [LICENSE](LICENSE).
