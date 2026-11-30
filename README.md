# edgeComputingIoT

IceSense measures a figure skating training with an MPU-6886 on the skate and a Portenta H7. The board computes jumps, spins, falls, strides and pauses, and shows them on the phone over its own Wi-Fi. Three toe taps on the ice start the training, three more end it.

| Folder | What it holds |
| --- | --- |
| `code/app` | Training firmware, details in `code/app/README.md` |
| `code/logger` | Earlier firmware that only records the raw samples |
| `log/` | Sessions captured on the ice |
| `docs/` | Datasheets, pinouts, project plan |
| `OscarVideoAnalyzer/` | From a skating video to a reviewed session recap |

## Wiring

The MPU-6886 (M5Stack Grove unit) is on I2C0: SDA on PH8 (J1-44), SCL on PH7 (J1-46). Grove port A, left to right: SCL, SDA, 5V, GND.

![Portenta H7 pinout](docs/portentaH7/portenta/pinout.png)

![MPU6886 Grove pinout](docs/portentaH7/gyroMPU6886/pinout.png)

## Flash the board

Once, install PlatformIO and pyserial:

```bash
curl -fsSL -o get-platformio.py https://raw.githubusercontent.com/platformio/platformio-core-installer/master/get-platformio.py
python3 get-platformio.py
pip3 install pyserial
```

Plug the Portenta in over USB. From `code/app`:

```bash
python3 tools/inject_real_data.py flash imu       # on the ice, with the MPU-6886
python3 tools/inject_real_data.py flash imu raw   # same, and keeps the raw 500 Hz log
python3 tools/inject_real_data.py flash usb       # desk test: the computer plays a log in place of the sensor
python3 tools/inject_real_data.py                 # with the usb firmware, replays logs from log/ and prints the reports
```

On the ice:

1. Join the `IceSense` Wi-Fi (password `icesense`) and open `http://192.168.4.1`.
2. Press **Start training**, then tap the toe pick three times on the ice.
3. Skate. To finish, tap three times again, or press **Stop training**.

## Oscar Video Analyzer

It finds the spins, the jump candidates and the pauses in a skating video, and listens for the element names said near the phone. You review each point in the browser, mark takeoff and landing frame by frame, and export the analysis.

![Oscar Video Analyzer, review screen](OscarVideoAnalyzer/docs/review.png)

Once, on a Mac:

```bash
brew install python@3.13 ffmpeg
```

Start it:

```bash
./OscarVideoAnalyzer/run.command
```

or double-click `run.command` in the Finder. The first start installs what it needs (about 1 GB). Then the browser opens, and everything happens in the page:

1. **Choose a video**, from the Finder or by pasting its path.
2. **Click the skater** and start the analysis, about 2 minutes per minute of video.
3. **Review**: `↑` `↓` move between points, `Y` / `N` real or not, `S` / `D` takeoff and landing, `A` adds a missed point. Drag the edges of a block to resize it, its middle to move it.
4. **Export analysis** saves the recap as TXT or JSON, also in `OscarVideoAnalyzer/videos/`.

More in `OscarVideoAnalyzer/README.md`.
