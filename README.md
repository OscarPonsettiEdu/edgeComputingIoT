# IceSense

IceSense measures a figure skating training session using an MPU-6886 IMU strapped to one skate and an Arduino Portenta H7. The board itself computes the jumps, spins, falls, strides and pauses, and serves the results to a phone over its own Wi-Fi. Three toe taps on the ice start a training session, and three more end it.

[![IceSense, the video](presentation/finalCadModel/video_poster.jpg)](presentation/finalCadModel/IceSense_final_video.mp4)

▶ [IceSense_final_video.mp4](presentation/finalCadModel/IceSense_final_video.mp4): assembly of the box, the skate on the ice and the phone app (1080p, 104 s).

| Folder | Contents |
| --- | --- |
| [`code/`](code) | Firmware for the board, the engine that computes the metrics, the phone page and test tools ([tree below](#code)) |
| [`log/`](log) | Raw IMU logs recorded on the ice, with the notes of each session |
| [`presentation/`](presentation) | CAD of the box, the animation and, for every logged session, a report with videos of the app |
| [`docs/`](docs) | Datasheets, pinouts and CAD of the board and sensor, the project plan, app screenshots |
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
  - `IceSense_BOX.step`: CAD of the box with the board, the sensor and the battery.
  - `skate.stl`: the skate.
  - `IceSense_animation.blend`: the Blender scene.
  - `IceSense_final_video.mp4`: the full video.
  - `cad.png`.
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
python3 tools/inject_real_data.py flash usb       # flash the HITL firmware
python3 tools/inject_real_data.py                 # pick a log (or a whole folder): each one is a training, the report comes back
python3 tools/stream_imu.py "log/RealLogs/TestSession1/session3/session 1-2.bin" --from 35
```

- **`inject_real_data.py`** starts each training itself, so it replays any log, with or without taps. It prints the report and compares it with the reference events, where there are any (`tools/session3.json`).
- **`stream_imu.py`** behaves like the sensor and nothing more. You press **Start training** on the phone, and the toe taps inside the log start the training. With `--tap-end`, three real taps appended at the end close it.

### 2. Real sensor (`imu`)

```bash
python3 tools/inject_real_data.py flash imu       # on the ice, with the MPU-6886
python3 tools/inject_real_data.py flash imu raw   # same, and also keeps the raw 500 Hz log
```

On the ice:

1. Join the `IceSense` Wi-Fi (password `icesense`), open `http://192.168.4.1` and press **Start training**.
2. Tap the toe pick on the ice three times, about half a second apart. The phone beeps and says "Start training signal received".
3. Skate. To finish, tap three times again or press **Stop training**.
4. Download the report as JSON and, with `raw`, the raw log, which can then be replayed in HITL.

Adding `raw` works in both builds and keeps `session.bin`, so replaying it gives the same report. Every check in this README was run first on the computer: `tools/check_taps.py` builds the same engine with clang and runs it on every log. Then it was run on the board through HITL, and the board matched the computer field by field. Details are in [`code/app/README.md`](code/app/README.md).

## What is measured, and the physics behind it

One IMU on the **left** skate, sampled at $f_s = 500$ Hz ($\Delta t = 2$ ms): accelerometer $\vec a$ in g (±16 g), gyroscope $\vec\omega$ in °/s. At 500 Hz the accelerometer has a 218 Hz bandwidth, which leaves room above the 50 Hz high-pass used for the blade. Every rule uses magnitudes or angles between vectors, so none depends on how the box is mounted on the skate.

### 1. From raw samples to five signals

```text
            ┌─ |a| ── high-pass 50 Hz ── blade vibration v ── envelope e ──► contact on/off ─► strides, skate airtime
 IMU 500 Hz ┼─ a⃗ ─── low-pass 1 Hz ──── gravity g⃗ ── angle to up û ─────► tilt cos θ ──────► spin type, falls
            └─ ω⃗ ─── minus bias b⃗ ───── |ω|, ∑ω⃗Δt ─────────────────────► rotation ─────────► activity, spins, jumps
```

**Magnitudes.** The gyro bias $\vec b$ is removed first.

$$
\lvert a\rvert = \sqrt{a_x^2 + a_y^2 + a_z^2} \qquad \lvert\omega\rvert = \lVert \vec\omega - \vec b \rVert
$$

**Gyro bias.** Relearnt on every 2 s window where the skate stands still: $\sigma(\lvert a\rvert) < 0.05$ g, mean $\lvert\omega\rvert < 50$ °/s and every gyro axis with $\sigma < 6$ °/s. Then $\vec b$ = mean of $\vec\omega$ over the window.

**Blade vibration.** While the blade slides, friction makes it rattle at 0.5–3.5 g above 50 Hz; with the skate in the air it drops to about 0. Gravity and body motion live below 50 Hz, so a 4th-order Butterworth high-pass keeps only the blade:

$$
v[n] = \mathrm{HP}_{50\,\mathrm{Hz}}\big(\lvert a\rvert\big)[n] \qquad e[n] = e[n-1] + 0.05\,\big(\lvert v[n]\rvert - e[n-1]\big) \quad (\approx 4\ \mathrm{Hz})
$$

**Gravity and tilt.** A one-pole low-pass of $\vec a$ at about 1 Hz is gravity in the skate frame. The skate's "up" $\hat u$ is the mean of $\vec a$ on calm samples ($0.8 < \lvert a\rvert < 1.2$ g, $\lvert\omega\rvert < 100$ °/s), with a 15 s time constant, because the mount moves between sessions. The tilt of the skate is the angle between the two:

$$
\vec g[n] = \vec g[n-1] + 0.0125\,\big(\vec a[n] - \vec g[n-1]\big) \qquad \cos\theta = \hat g \cdot \hat u
$$

**Rotation.** The angle turned over an interval is the length of the integrated angular rate vector. Integrating the vector, not $\lvert\omega\rvert$, ignores the wobble of the foot:

$$
\theta = \Big\lVert \sum_{n} \vec\omega[n]\,\Delta t \Big\rVert \qquad N_{\text{turns}} = \frac{\theta}{360^\circ}
$$

This is used for spin turns and turns in the air. The jump checks use the total angle turned instead, whatever the axis:

$$
\theta_{0.8} = \sum_{\text{last } 0.8\,\mathrm s} \lvert\omega[n]\rvert\,\Delta t
$$

### 2. Activity and pauses

The training is cut into 2 s windows. A window is **still** when there are no pushes or impacts and the skate does not turn:

$$
\sigma\big(\lvert a\rvert\big) < 0.05\ \mathrm g \quad\land\quad \overline{\lvert\omega\rvert} < 11\ ^\circ/\mathrm s
$$

A glide keeps $\lvert a\rvert$ flat but still turns at 14–50 °/s; standing reads 3–8 °/s. Five still windows in a row (10 s) make a **pause**. Active time is the sum of the other windows.

### 3. Strides

A stride is one cycle of the instrumented skate: on the ice, push, lifted, set down. Contact comes from the envelope $e$ with hysteresis:

| State | Condition |
| --- | --- |
| on the ice | $e \ge 0.35$ g |
| lifted | $e < 0.11$ g for 0.2 s |

A stride is a contact of **at least 0.5 s**, then **at most 2.5 s** in the air with the leg swinging (peak $\lvert\omega\rvert \ge 120$ °/s), then a set-down. It counts 0.25 s after the set-down, unless a jump landed or a spin ran in between. Shorter contacts are steps or toe stops; longer airs are spins on the other foot.

$$
\text{cadence} = \frac{60 \cdot \text{strides}}{T_{\text{active}}}\ \ [\text{strides/min}]
$$

The right skate leaves no trace on the left one, so this counts the pushes of one foot only.

### 4. Spins

A spin is a fast, sustained rotation on one foot. The rate is smoothed over 0.2 s, $\bar\omega = \text{mean}_{0.2\,\mathrm s}\lvert\omega\rvert$:

| Phase | Condition |
| --- | --- |
| candidate | $\bar\omega > 360$ °/s |
| confirmed spin | $\bar\omega > 415$ °/s for 1 s |
| end | $\bar\omega < 290$ °/s for 0.3 s |

**Turns and speed.** The spin axis drifts in the skate frame as the foot tilts, so the rotation is integrated in 1 s blocks $B_k$ (about one turn each) and the block angles are added:

$$
N = \frac{1}{360^\circ} \sum_k \Big\lVert \sum_{n \in B_k} \vec\omega[n]\,\Delta t \Big\rVert \qquad \text{rpm} = \frac{60\,N}{T}
$$

**Upright or sit.** The sensor skate is the free foot. In a sit spin it is held level, in an upright spin it hangs tilted:

$$
\overline{\cos\theta}_{\text{spin}} \ge 0.69 \Rightarrow \text{sit} \qquad\qquad \overline{\cos\theta}_{\text{spin}} < 0.69 \Rightarrow \text{upright}
$$

A wide upright spin also holds the foot level, because the centripetal acceleration of the free foot leans the measured gravity:

$$
a_c = \omega^2 r \qquad \text{e.g. } \omega = 500\ ^\circ/\mathrm s = 8.7\ \mathrm{rad/s},\ r = 0.5\ \mathrm m \ \Rightarrow\ a_c \approx 38\ \mathrm{m/s^2} \approx 3.9\ \mathrm g
$$

The rotation axis is not fooled by it. In an upright spin the body turns about the vertical, which is the skate's up direction. A spin read as sit turns upright when, over the middle 20–80 % of the spin (samples with $\lvert\omega\rvert > 300$ °/s):

$$
\overline{\hat\omega \cdot \hat u} > 0.78
$$

### 5. Jumps

A jump is found at its **landing** and checked backwards in time.

| Step | Physics | Rule |
| --- | --- | --- |
| 1. Landing impact | the blade hits the ice | $\lvert a\rvert > 6$ g and $v$ jumps by more than 1 g within 20 ms. The centripetal $\lvert a\rvert$ of a spin also passes 6 g, but smoothly |
| 2. Skate airtime $t_{\text{air}}$ | no friction, no vibration | the blade was silent for $t_{\text{air}} \ge 0.15$ s before the landing |
| 3. Rotation | the body turned into the jump | $\theta_{0.8} = \sum\lvert\omega\rvert\,\Delta t$ over the 0.8 s before the impact: at least 320° (case A) or 200° (case B), at most 500° |
| 4. One jump per landing | takeoff hits and run-out are weaker | impacts closer than 1.5 s are one jump (the strongest), except a combination with the blade back on the ice in between |
| 5. Not near a spin | leaving a spin puts the foot down | no jump from 0.5 s before to 4 s after a spin, except case A landings whose 0.8 s of rotation lie after the spin |

**Which jump.** The skate airtime tells which skate left the ice last:

```text
t_air ≤ 0.65 s   → case A: the sensor skate took off last, its airtime is the flight
    t_air < 0.31 s      → loop       (0.18–0.26 s measured)
    t_air ≥ 0.31 s      → toe loop   (0.37–0.49 s: the skate leaves first, the other pick last)
0.8 ≤ t_air ≤ 1.4 s → case B: the skate was already in the air, takeoff from the other foot
    θ_0.8 ≥ 326°        → salchow    (a full turn, 348–370° measured)
    θ_0.8 < 326°        → waltz      (half a turn, 227–305° measured)
```

A case B landing can also be a plain step onto the sensor skate. In free flight the whole body falls, so the accelerometer on the free foot feels only its own swing and rotation and $\lvert a\rvert$ drops well below 1 g (0.34–1.27 g before every real waltz). In a step the body stays on the other foot. It is a step, not a jump, when in the 0.6 s before the landing the 50 ms mean of $\lvert a\rvert$ never drops below 1.33 g **and** the mean $\lvert\omega\rvert$ stays under 360 °/s.

**Flight time and height (case A only).** Takeoff is where the jump rotation starts; for a toe loop it is the dip in $\lvert\omega\rvert$ when the pick lets go. Landing is the impact, so $t = t_{\text{land}} - t_{\text{take}}$. For a ballistic flight that takes off and lands at the same height, the centre of mass rises for $t/2$:

$$
v_0 = g\,\frac{t}{2} \qquad h = \frac{v_0^2}{2g} = \frac{g\,t^2}{8} \qquad \Delta h = \frac{g\,t}{4}\,\Delta t
$$

A 0.5 s flight is 31 cm. A timing error of 10 ms moves it by about 1.2 cm, one sample (2 ms) by about 0.25 cm. Height is shown only for $0.1\ \mathrm s \le t \le 0.65$ s. In case B the takeoff is on the other skate, so flight and height are not measured.

**Turns in the air (case A, experimental).** $N = \lVert\sum\vec\omega\,\Delta t\rVert / 360^\circ$ from takeoff to landing. Loops and toe loops give 0.50–0.64 turns in the air at 96–113 rpm: the rest of the turn happens on the ice.

**Height over the training (fatigue, experimental).** Computed on the page from at least 6 case A heights: mean of the first third against the last third, and a linear trend in cm per 10 min. A change smaller than $\sigma/2$ counts as "about the same".

### 6. Falls

After a fall the skate lies on its side instead of standing on the blade. Every impact of at least **10 g** is checked, also next to a spin or after a failed jump, which the jump rules reject:

$$
\cos\theta < \cos 55^\circ = 0.574 \quad \text{for at least 60 \% of the samples from 0.5 s to 2.0 s after the impact}
$$

At most one fall every 3 s.

### 7. Toe taps (start and end signal)

Three taps of the toe pick while standing:

| Check | Rule |
| --- | --- |
| tap | impact $\ge 12$ g (they saturate ±16 g), 60 ms dead time so that one ringing tap counts once |
| rhythm | gaps of 0.3–0.9 s, and regular: $\text{gap}_{\max} \le 1.4\,\text{gap}_{\min}$ |
| standing | 0.5 s calm before and after ($\lvert a\rvert < 6$ g, $\lvert\omega\rvert < 200$ °/s), mean $\lvert\omega\rvert < 150$ °/s between the taps |

The training starts 0.56 s after the third tap.

### 8. How the thresholds were chosen, and results

Every threshold sits in the middle of the range where all annotated sessions stay correct (17 real logs, checked against video).

| Check | Result |
| --- | --- |
| Loop vs. toe loop | 13 of 13 |
| Waltz vs. salchow | 25 of 25 |
| Upright vs. sit | 20 of 21 |
| Spin duration | 0.45 s mean error over 21 spins |
| Spin turns | 0.55 turns mean error |
| Falls | 3 of 4, no false falls |
| Start taps | the three real start sequences found, and no false trigger |

The full rules and every measurement are in [`code/app/README.md`](code/app/README.md).

## Code

```text
code/
├── app/                            training firmware (the one in use)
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
│       ├── inject_real_data.py     flash usb|imu [raw]; replay logs to the board (HITL) and read the report
│       ├── stream_imu.py           play a log as the sensor, started by Start + taps
│       ├── check_taps.py           build engine + tap detector with clang, run them on every log
│       ├── training_sim.cpp        one training as on the board, on the computer
│       ├── tap_check.cpp           tap detector on one log
│       ├── check_raw.py            check a raw log downloaded from the board
│       ├── web_preview.py          serve the page locally with a report, no board needed
│       ├── build_page.py           inline web/ into src/m7/page_data.h before every build
│       └── session3.json           reference jumps and spins of session 3, from video
└── logger/                         first firmware: only records the raw IMU log (session.bin)
    ├── platformio.ini
    ├── src/                        M7 page and Wi-Fi, M4 sampling, QSPI session log
    └── tools/                      flash.py, inject_synth.py, session_to_csv.py
```

## Oscar Video Analyzer

This tool finds the spins, the jump candidates and the pauses in a skating video, and listens for the element names said near the phone. You review each point in the browser, mark the takeoff and landing frame by frame, and export a recap. It was used to label the skating videos of the test sessions.

```bash
brew install python@3.13 ffmpeg      # once
./OscarVideoAnalyzer/run.command     # first start installs what it needs (about 1 GB)
```

More in [`OscarVideoAnalyzer/README.md`](OscarVideoAnalyzer/README.md).

## License

See [LICENSE](LICENSE).
