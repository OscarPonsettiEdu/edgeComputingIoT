# IceSense app

The app is the training firmware for the Portenta H7. It replaces `code/logger`. The board stores a training report, and, in a firmware flashed with `raw`, also the raw log (see *Raw log*). The phone page runs on the M7, the same way the logger page does, and is online as soon as the board powers on. Start training on the page arms the board, and three toe taps on the ice start the training. Three more toe taps end it. The build in use is the live one (below): the Wi-Fi stays on, and Stop training on the page can end the training too. The product build turns the Wi-Fi off on the ice.

How to flash the board and use the scripts in `tools/` (hardware in the loop, phone test, tap check) is in the README at the repo root, section *Flash and test*.

## Cycle

This is the product cycle (`ICESENSE_LIVE=0`). The live build in use differs only in what the next section lists.

```mermaid
stateDiagram-v2
  [*] --> Ready: power on
  Ready --> Waiting: Start training
  Waiting --> Training: three toe taps
  Training --> Results: three toe taps
  Results --> Waiting: New training session
  Ready --> [*]: power off
  Results --> [*]: power off
  Ready --> Ready: reboot
  Results --> Ready: reboot

  Ready: Wi-Fi and page on, metrics empty
  Waiting: Wi-Fi off, M4 listens for the taps only
  Training: Wi-Fi off, M4 reads the IMU, M7 wakes to compute
  Results: Wi-Fi and page back on, report shown
```

1. **Power on.** The M7 brings up the `IceSense` access point and serves the page at `http://192.168.4.1`. Every metric is shown empty.
2. **Start training.** The page warns that the Wi-Fi is about to turn off and that three toe taps on the ice start the training. Then the M7 shuts the radio down. The M4 starts sampling the IMU.
3. **Three toe taps to start.** The M4 samples the IMU but passes nothing to the M7: it only listens for the taps. Half a second after the third tap the training starts, so walking to the ice is not in the report.
4. **Training.** The M4 samples the MPU-6886 at 500 Hz. The M7 sleeps and wakes only when the M4 has a stretch of data to process. It updates the metrics and writes the report to flash.
5. **Three toe taps to finish.** The M4 detects them and wakes the M7. The M7 closes the report and turns the Wi-Fi and the page back on. The page shows the results.
6. **New training session.** The old report is deleted and the cycle restarts from step 2.

```mermaid
sequenceDiagram
  participant P as Phone
  participant M7
  participant M4
  participant F as QSPI flash
  P->>M7: Start training
  M7-->>P: "Wi-Fi turns off, three toe taps on the ice start the training"
  M7->>M4: start
  M7->>M7: Wi-Fi off, sleep
  M4->>M4: listen for the taps only
  M4->>M4: three toe taps, training starts
  loop training
    M4->>M4: sample IMU at 500 Hz
    M4->>M7: wake, data ready
    M7->>F: update report
  end
  M4->>M7: three toe taps
  M7->>F: close report
  M7->>M7: Wi-Fi on
  P->>M7: open page
  M7-->>P: report
```

## Live build (current)

`ICESENSE_LIVE=1`, the default in every environment, differs from the cycle above in two things only:

- The Wi-Fi stays on during the training, and the page shows the metrics as they come, every 0.4 s.
- Stop training on the page ends the training too, besides the three toe taps. Start training still waits for the three toe taps. While it waits the page shows *Waiting for taps* and a Cancel button. When the taps arrive the phone beeps, says "Start training signal received" and vibrates. When three taps end the training it says "Stop training signal received" (see *Page*).

Everything else is the product. The report goes to the QSPI flash when the training starts, every 10 s, and on every new spin or jump. It is closed when the training stops. After a power loss the board boots with the partial report and the page marks it as interrupted. `ICESENSE_LIVE=0` brings back the product: Wi-Fi off on the ice, three toe taps to start and three to finish.

The USB build (hardware in the loop) runs the same training, with the samples from the computer instead of the sensor. Start on the page waits for the three toe taps in the stream, as on the ice. `tools/stream_imu.py` plays a log that way: it waits for Start on the phone and only sends samples. Three more taps in the stream end that training, and the board sends the report back. `tools/inject_real_data.py` starts each training itself with `ICESNEW`, which neither waits for taps nor ends with them, so it replays every log, also session 1 and 2 that open with taps. It ends the training with `E` and reads the report back. `ICESGET` prints the report the board holds, for example the one loaded from flash after a reboot. How to use the scripts is in the README at the repo root, section *Flash and test*.

The report and the Wi-Fi share one QSPI device, the default one. mbed allows one `QSPIFBlockDevice` per chip select: a second one on the same pins fails to init with -4006, and until this fix the report was never written to flash. The Wi-Fi still uses the QSPI for a moment after it starts: a mount right then fails with -4001 and leaves the driver unusable until the next reset. So the flash is mounted 5 s after the Wi-Fi starts, and a Start pressed earlier waits for it.

Cancel before the three taps goes back to Ready, without a report. In the USB build a stream closed with `E` before the taps still gets its empty report back.

### Raw log

A firmware flashed with `raw` (`inject_real_data.py flash usb raw`, `flash imu raw`) keeps the raw log next to the report, on the HITL build as on the ice. It is the `session.bin` of `code/logger`, written the way the logger writes it:

- every sample the engine gets, as the int16 values came from the sensor or the USB stream, so a replay of the file gives the same report;
- ICESLOG1, a blank 64-byte header on flash and the real one in `session.hdr`, written on close: rewriting byte 0 of a long LittleFS file copies every block;
- append only, a 32 KB stdio buffer and a flush every 2 s: a power loss costs the last 2 s, and the download then makes the header from the file size with `clean_stop` 0;
- it stops 256 KB before the partition is full, so the report always has room; the training goes on and the page says so;
- the download opens the file once and streams it in 1 KB chunks, sending every byte (`writeAll`).

The page has two buttons under the results. **Download report** saves `icesense-<id>-report.json`: the summary and every event, the same JSON the USB sender gets (`GET /report.json`). **Download raw log** saves `icesense-<id>-raw.bin` (`GET /raw`) once the training is closed; it stays grey in a firmware without `raw`. A new training deletes both, so download them first.

At 6000 bytes per second the 14.5 MB partition holds about 40 minutes of raw log per training. `tools/check_raw.py` checks a downloaded file: header, overflows, and with `--source` the samples against the log sent over USB, byte for byte.

### No limit on the training

The report has no fixed lists. The engine keeps the totals (pauses, spins, jumps, falls, strides, times) and hands out every finished event once. The firmware appends each event to `report.log` on the flash, 44 bytes each: the partition holds about 340 000. The summary (`report.evt`: totals, times, cadence) is a few hundred bytes, rewritten every 10 s and on every new spin or jump. After a power loss the totals are counted again from `report.log`, which is always ahead of the summary. The cadence keeps 180 buckets and merges pairs when full, so it fits any length too.

The page reads the summary from `/report` every second and only the new events from `/events?from=N`, so neither the board nor the page grows with the training. On the computer, session 2 repeated ten times (72 min) gives exactly ten times its totals: 200 jumps, 50 spins, 10 pauses, 580 strides. The 11 logs give the same events as before the change.

The report keeps only what the page uses. The landing quality, the old consistency index, the gyro bias and the peak rotation of a spin (it is the peak rpm times 6) are gone.

#### What goes to flash, and how long a training can last

| Record | Size | Written |
| --- | --- | --- |
| Summary (`report.evt`): times, strides, cadence, totals | 408 bytes | rewritten every 10 s and on every new spin or jump |
| Header (`report.sum`): open/closed, training id | 32 bytes | with the summary |
| Event (`report.log`): one pause, spin, jump or fall | 44 bytes | appended once, when the event ends |

The raw log was 6000 bytes per second, about 21 MB per hour: the 14.5 MB partition did not hold an hour. The report writes about 170 KB per hour, almost all of it the summary; the events add about 10 KB (session 2 makes 26 events in 7 min 12 s, about 220 per hour).

- **Space.** 14.5 MB hold about 290 000 events: at the session 2 rate, more than 1000 hours of training.
- **Wear.** The QSPI chip takes about 100 000 erases per 4 KB sector, and LittleFS spreads the writes over the partition, about 3700 blocks. Even with one erase per save, each block is erased about once every 7 hours of training.
- **Software.** The sample counter is 32 bit: at 500 Hz it runs out after 49 days in a row. Times, cadence and totals last longer.
- **Battery.** The real limit. The live build keeps the Wi-Fi on for the whole training. Not measured yet.

The fixed sizes left in the engine hold only what is in flight, never the number of events in a training:

| Constant | Size | Holds | Loses data? |
| --- | --- | --- | --- |
| `kOutbox` | 16 | finished events waiting for flash | no: emptied after every sample, 1-2 at most arrive at once |
| `kRecentSpins` | 4 | last spins, to drop the jumps next to a spin | no: a jump waits a few seconds, only the last spins matter |
| `kMaxCadence` | 180 | stride cadence buckets | no: when full, pairs merge |
| `kHist` | 6 s | sample history, for takeoff and landing | no: the window a jump needs |
| `kMaxPending` | 32 | impacts waiting for their 2.5 s landing window | not on the logs: a few at a time. It was 8; 32 leaves room for many separate jumps inside one long rotation |

#### Checked on the board against the computer

The board ran the USB build at 500 Hz, the sensor rate, and the computer ran the same engine (`clang++` on the Mac) on the same samples.

| Test | Board | Computer |
| --- | --- | --- |
| `session 1-2` (taps) + session 2 twice, 16.1 min, started by the three taps | start at 37.69 s of the log; 929.42 s of training; 40 jumps, 10 spins, 3 pauses, 0 falls, 121 strides, 53 events. With the strides it ran again from the same sample, started by `ICESNEW` | same, field by field: times, strides, cadence, totals and every event |
| Same log, 340 s sent without closing, then reboot | report open (page: interrupted), summary at 302 s of 302.3 s sent; totals counted again from `report.log`: 1 pause, 5 spins, 6 jumps, 12 events | the 12 events are the first 12 of the full run, unchanged |
| Session 3 log 7, 67 s | 4 case A jumps, flights 0.32, 0.32, 0.29, 0.30 s | same as `tools/session3.json` |
| Session 2 repeated ten times, 72 min | not run at 500 Hz (72 min) | 200 jumps, 50 spins, 10 pauses, 580 strides: exactly ten times session 2 |

The old caps were 32 jumps and 16 spins: the 16 min test passes the jump cap, the 72 min run passes both. After a power loss only the last moments of the summary are lost, at most 10 s; the events are written as they end, so none is lost.

Do not replay a log faster than real time to save time. The training thread has a higher priority than the Wi-Fi: at full USB speed it takes the core, about 3 times real time, and the page stops answering. At 500 Hz the core is almost idle.

## Page

The page is a normal web page in `web/`: `index.html`, `style.css` and `app.js`. `tools/build_page.py` inlines the stylesheet and the script into the HTML and writes `src/m7/page_data.h`, which the M7 serves at `/` in one request. PlatformIO runs it before every build (`extra_scripts` in `platformio.ini`), so the firmware always carries the current `web/` files. Do not edit `page_data.h`.

To work on the page without flashing, `tools/web_preview.py` serves `web/` as it is and answers the board's requests:

```
python3 tools/web_preview.py                      # sample report, results
python3 tools/web_preview.py <report.json>        # any full report, e.g. tools/reports/...
python3 tools/web_preview.py --state waiting      # ready, waiting, training, results, interrupted
python3 tools/web_preview.py --play 20            # replays the training 20x faster, as live
python3 tools/web_preview.py --board 192.168.4.1  # local page, data from the real board
```

Open `http://localhost:8000`, edit a file in `web/`, reload. `web/sample_report.json` is a real report from the board (session 2 + session 3 logs 6 and 12, 10 min).

**Layout.** The simple numbers come first: the scoreboard (time, jumps, spins, best jump, strides, falls, time moving), then the best of the training, then the overview (jumps by type, spins, session timeline), then the details (height over time, turns per jump, strides, moving and still, every jump). On a phone it is one column. From 960 px the scoreboard, the bests and the board sit on the left and the rest on the right; from 1200 px the cards pair up. Charts are drawn at the width of their card, so their text stays 12 px on any screen, and they redraw when the window changes size. The session timeline draws only the lanes with data and grows with them: loops and toe loops in one band, waltzes and salchows in another, two rows each at most; dots up to 40 jumps, thin ticks above.

**Look.** Two themes, light and dark, chosen by the phone or computer setting (`prefers-color-scheme`) and switched live when the setting changes; the chart colors are read from the theme. Light is rink ice, a pale blue-grey; dark is night blue. Cards are translucent over two large skater figures in the background, and the night-rink scoreboard carries one skater per state: arms up when ready, a glide while waiting for the taps, a spiral while training, a Biellmann spin with the results. The four silhouettes are SVG paths traced from reference images with OpenCV, in `web/index.html`. Chart colors: light blue, rose, teal, orange (palette check passed on the light card); dark the dark steps of the same hues, where rose and teal are close for color-blind eyes but never share a lane, and loops are full marks and waltzes rings.

**Kept:** the board info (M4 and M7 on/off, current activity), the reboot button and the small gyroscope feed.

**Added:** the training metrics, a Start training button, a New training button, and a power-off button.

**Start and end by toe taps:** after Start training the page shows *Waiting for taps*, and in the live build a Cancel button. When the board sees the three taps, the page beeps twice, says "Start training signal received" with a voice installed on the phone (the board has no internet) and vibrates. When three taps end the training it says "Stop training signal received" (the status field `tap_end`), not when Stop or the sender end it. The touch on Start training unlocks the sound, because browsers play none before the page is touched. The page must stay open with the screen on. iPhones do not vibrate from a web page. The page checks `/status` every second, so the announcement comes 1-1.5 s after the third tap.

**Removed:** everything about the log file: the log minutes, the rate, stop, download and delete of `session.bin`.

The metrics are the seven of the project plan (`docs/IceSense/project_plan_portenta_h7.pdf`):

| # | Metric |
| --- | --- |
| 1 | Active and still time |
| 2 | Stride cadence of the instrumented skate |
| 3 | Spin detection, duration, turns, rpm, upright or sit |
| 4 | Jump count and type: loop, toe loop, waltz, salchow |
| 5 | Flight time and jump height |
| 6 | Turns per jump (experimental) |
| 7 | Height over the training, the fatigue index (experimental) |

Landing quality was a metric too, and it is gone from the engine, the report and the page. The spread of the rotation after the landing ranked the two annotated bad landings highest, but with one bad landing sure on video there was no threshold, and the number was hard to read.

## Sampling

The app samples at 500 Hz. At that rate the gyroscope bandwidth is 176 Hz, the same setting used at 1000 Hz, and the accelerometer bandwidth is 218 Hz. Every metric fits in that band. The 50 Hz high-pass that finds blade contact (impact sharpness, skate airtime) still has room up to 218 Hz.

250 Hz is the lowest rate that still leaves a band above 50 Hz (accelerometer bandwidth 99 Hz). At 100 Hz the accelerometer filter stops at 45 Hz, so that high-pass has nothing left to measure.

## The report

The M7 updates the report while the training runs. It keeps running totals and one record per event (spin, jump, fall), not the samples. The report survives a power loss, and the page reads it when the training ends. A new training session deletes it.

### Active and still

Every 2 s window is active or still. A window is still when the spread of |a| stays under 0.05 g and the mean rotation stays under 11 dps. A window where every gyro axis is steady enough to update the bias also counts as still, so a wrong starting bias cannot hide a stop. Ten seconds of still windows in a row make a pause.

A glide without pushes keeps |a| flat, but the skate still turns. Standing on the ice stays at 3-8 dps. The glide between the pushes and the toe stops in session 3-4-5 turns at 14-50 dps, and the old 50 dps limit counted it as a pause. The checklist has two still steps, step 1 in log 1-2 and step 5 in log 3-4-5. Both are found: 38-54 s, and 104 s to the end of the log. The pauses on the 11 logs do not change between 8 and 15 dps, so 11 sits in the middle. The recaps do not mark pauses, so active time is not yet checked against a timed reference.

### Jump and spin types

Each jump and spin event carries its type. The rules use values the engine already computes, so they cost one comparison each.

| Type | Rule | On the logs | Right |
| --- | --- | --- | --- |
| Loop or toe loop (case A) | sensor skate in the air longer than 0.31 s: toe loop | loops 0.18-0.26 s, toe loops 0.37-0.49 s | 13 of 13 |
| Waltz or salchow (case B) | rotation in the 0.8 s before the landing of at least 326 deg: salchow | waltzes 227-305 deg, salchows 348-370 deg | 25 of 25 |
| Upright or sit spin | mean cos of the skate tilt during the spin of at least 0.69: sit, unless the rotation axis says wide (below) | sit 0.71-0.88, upright 0.30-0.67 and one 0.81 | 20 of 21; TestSession2 session 6: 7 of 7 |

The labels are the session notes, matched to the detected jumps and spins in order (session 2: the video runs 24.5 s behind the log). A waltz is half a turn in the air and a salchow a full one, so the rotation before the landing splits them with a 43 deg gap; every salchow also reaches the 1.4 s airtime limit. The case B flip of session 2 (4:10) reads 251 deg and comes out as a waltz: the four types are the ones the skater does. The sensor skate is the free foot in a spin: in a sit spin it is held level, in an upright one it hangs tilted. The upright spin it gets wrong is the first of session 1 (0:39), and the video shows why: a wide spin with the free foot held out level, as in a sit spin. The second (0:46), 0.67, is wide too, with the foot out and then brought in. So a wide upright spin with the free foot held level can read as sit by the tilt. The tilt is measured on gravity, and the centripetal |a| of the free foot leans it. The rotation axis is not fooled: the cos between |w| and the skate up (mean of the calm samples before the spin), sample by sample above 300 dps and averaged over the core of the spin (20-80 %), reads 0.86 on the two wide spins of TestSession2 session 6 (9:44 and 10:26 on video) and at most 0.69 on every sit spin of the 17 logs. A spin read as sit above 0.78 is upright; the result is the same for any limit from 0.72 to 0.84. The 0:39 spin of session 1 reads 0.71 and stays sit. The sit spins of session 3-12 end with one upright turn and still read sit, and the short, unsteady sit spin of session 3-6 (1:09) too. The skater spins on the right foot in every spin, so the sensor skate is always the free foot.

Checked on video (2026-11-22): the waltz of session 3-9 at 0:19, the closest to the threshold (304 deg), is half a turn; the salchow of session 2 at 1:36 (348 deg) is a full turn; the jump of session 2 at 4:10 is a flip and reads as a waltz; the fall of session 3-6 at 1:18.1 on video is the one found at log 88.78 s (offset -10.4 s, 1:18.4).

The page counts the jumps per type, with the mean and best height of loops and toe loops, and shows the type in every row and chart.

### Height over the training

Metric 7, the fatigue index, now uses only the height of loops and toe loops, which is measured. The landing quality it used before is gone. The page computes it from the events, so it costs nothing on the board. It needs at least 6 of those jumps. It compares the mean height of the first third of them with the last third and draws a straight trend line (cm per 10 min). It also shows how much one jump differs from the next (the standard deviation of the heights), and calls a change smaller than half of that "about the same". On session 2: 12.6 cm on the first two, 12.3 cm on the last two, spread 1.7 cm, about the same. It stays experimental until a training with a real drop is recorded.

### Strides

The report counts strides: one stride is one cycle of the instrumented skate, on the ice, push, lifted, set down again (`strides`, `strides_per_min`). The sensor sees only the skate it is mounted on, so this is not the number of pushes of both feet. Doubling it is not reliable: feet do not always alternate (crossovers, two pushes on the same foot). The other skate leaves no mark of its own either. The skate on the ice does dip about 0.8 g sideways after each set-down, but the same dip shows up in the middle of 82% of the contacts, often more than once.

A stride is found from the blade contact. While the blade slides, |a| above 50 Hz rattles at 0.5-3.5 g; with the skate in the air it stays near 0. The engine follows that envelope (one-pole on |hp|, about 4 Hz, on at 0.35 g, off at 0.11 g). After 200 ms under the off level the skate is lifted. A stride is a contact of at least 0.5 s that ends with the skate lifted, followed by a set-down within 2.5 s. It counts 250 ms after the set-down, at the lift-off sample, unless a jump landed in between or a spin ran.

- Shorter contacts are steps, toe stops and taps.
- Longer airs are a spin on the other foot: the left skate is in the air for 4-6 s in every spin of the logs.
- In the air between two strides the skate swings: peak |w| 141-785 dps in log 3-4-5. Standing still after a glide also silences the blade, at 93 dps. So the air must reach 120 dps.

In log 3-4-5 the fast stretch gives 7 strides 1.8-2.4 s apart, so 14 pushes with both feet, as in the notes (about 14). The other two stretches give 6 and 6 where the notes say about 10 pushes with both feet, but the 3-4-5 video is not aligned and the notes are rough counts.

The old detector counted pushes as peaks of |a| band-passed at 0.5-5 Hz. It counted some contacts twice and missed others, 12 of its 62 pushes in session 2 fell within 1.5 s of a jump, and it counted pushes during the glide before a spin. It also depended on the vibration: with the board's 218 Hz accelerometer filter applied to the logs (recorded at 1 kHz with 420 Hz), session 2 went from 62 to 34. The stride count stays at 58, and 26-28 on log 3-4-5. Known limits: walking on the toe picks counts as strides, and a push that never lifts the skate is not seen. The 120 dps threshold rests on one stop, so session 2 moves between 58 and 71 strides from 120 down to 0 dps; a timed stretch of counted pushes on the ice would settle it.

The report also keeps the strides in 10 s buckets from the start (`cadence`), for the chart on the page. 180 buckets hold 30 min; after that, pairs merge and the bucket grows to 20 s, then 40 s, so any training fits. The last bucket ends at `dur_s`. This replaces the pushes of the last 10 s, which in a closed report only described the stop at the end of the training.

### Turns per jump

Case A only. The sensor is on the left skate, the landing foot of a skater who turns clockwise. Flight turns are 0.50-0.64 on loops and 0.50-0.62 on toe loops, at 96-113 rpm; the fastest spins peak at 146 rpm.

The turns before takeoff (0.8 s on the ice) include the entry, for example the three turn before a toe loop, so they are not part of the jump.

### Jumps and falls

The rules are checked against the session 3 videos (`tools/session3.json`) and the session 1 and 2 notes in `log/RealLogs/TestSession1/session*/sessionRecup.txt`. Every threshold sits in the middle of the range where all three sessions stay right.

- A landing is a sharp impact above 6 g. The centripetal |a| of a spin also passes 6 g, but with no high-frequency content, so it does not count.
- The instrumented skate must be off the ice for at least 0.15 s before the landing. Putting a foot down after a spin or a turn is not a jump.
- The body must rotate in the 0.8 s before the landing. Case A needs at least 320°: singles turn 370° or more there, and strokes reach 250°. Case B needs at least 200°: a waltz is half a turn, and a bad takeoff still reached 229°. Strokes with the free foot up that long stay under 175°.
- Impacts closer than 1.5 s are one jump. The landing is the impact that follows the airtime, not the takeoff hit or the run-out.
- A combination (waltz + loop, waltz + loop + loop) counts every jump: a landing whose own flight starts at least 0.3 s after the previous landing is a new jump, even inside 1.5 s.
- No jump is counted from 0.5 s before a spin to 4 s after it, except a case A landing (loop, toe loop) at least 0.8 s after the spin end, so that its 0.8 s of rotation lie after the spin. The toe loop right out of a spin of TestSession2 session 6 lands 1.2 s after it; the hop out of a spin of session 2 lands 0.25 s after it and stays out. Same result for any gap from 0.4 to 1.2 s. The foot put down out of a spin has the skate in the air for the whole spin, case B, and stays out too. A jump that falls inside a rotation still building up waits until that rotation either becomes a spin or stops.
- A case B landing read as waltz that is a step onto the sensor skate does not count. In a jump the body flies, so the free skate feels only its own swing: the 50 ms mean of |a| in the 0.6 s before the landing drops to 0.34-1.27 g on every real waltz of the 17 logs. A step leaves the body on the other foot: 1.38-2.05 g on the ten foot changes of TestSession2 session 5, which also turn under 345 dps. The rule asks for |a| above 1.33 g and |w| under 360 dps; same result for any |a| limit from 1.29 to 1.37 g. It also drops the case B part of the bad flip of session 2 (4:10), the step into the flip.
- **Case A** (loop, toe loop): the skate is off the ice for 0.65 s at most, so it took off last. The flight starts where the jump rotation starts. On video, a loop of 0.29–0.30 s comes out at 0.29–0.32 s. A toe loop is told apart by the skate airtime: 0.37-0.49 s against 0.18-0.26 s on a loop, because the skate leaves first and the toe pick of the other skate leaves last. Its flight starts at the dip of the rotation right after the skate leaves, when the pick lets go. On video the toe loop of log 7 at 48.55 s flies 0.29 s and comes out at 0.29 s; the rotation start gave 0.46 s and twice the height. The four toe loops of sessions 2 and 3 now fly 0.29-0.33 s, like the loops. The height is shown only for flights between 0.1 and 0.65 s.
- **Case B** (waltz, salchow): the skate is off the ice for 0.8–1.4 s, because it was already in the air before the takeoff. The takeoff happens on the other skate, so flight, height and turns are not measured. The report keeps the skate airtime.
- **Spins** start above 360 dps and need 1 s above 415 dps. Once a run is a spin it lasts until the rotation drops below 290 dps, because sit spins slow down to 280-350 dps before the exit. On 21 spins from the three recaps the duration error is 0.45 s.
- **Spin turns** add up the rotation in 1 s blocks, about one turn each, because the spin axis drifts in the skate frame. On ten spins with counted turns the mean error is 0.55 turns.
- **Fall**: after the impact the skate lies on its side, more than 55° from its usual up direction, for most of the next 1.5 s. A fall is stored apart and is not a jump. Every sharp impact of at least 10 g goes to this check, also next to a spin and without the rotation of a jump: falls out of a spin, or out of a jump gone wrong, do not pass the jump filters. One fall per 3 s. On the 17 logs: 3 of the 4 falls seen on video (session 3-6, TestSession2 sessions 3 and 6), 1.5-2 s after the fall, and no false one. The fall of TestSession2 session 1 is missed: she gets up within a second and the skate passes 55° for 19 % of the window.

Three session 2 jumps cannot be checked, because they are off camera: a case B jump 1 s before the 4:32 loop (log 295.6 s), and two case B jumps after the last salchow (log 349.3 and 355.9 s). Neither the notes nor the video confirm or rule them out.

## Toe taps: start and end signal

`lib/icesense_tap` finds the three toe taps at 500 Hz. With the sensor the M4 runs it: from Start to the third tap it passes no sample to the M7, so the walk to the ice is never in the report. It then runs again during the training, and three more taps end it, in the live build too. In the USB build the M7 runs it on the samples from the computer, in trainings started from the page or with `ICESTAP`. Only the M7 can turn the radio back on, because the Wi-Fi stack runs on that core.

The real taps, on the logs in `log/RealLogs/TestSession1`:

| Log | Taps (s) | Gaps (s) | Peak of \|a\| |
| --- | --- | --- | --- |
| `session3/session 1-2.bin`, confirmed on video at 0:05 | 36.12, 36.65, 37.14 | 0.53, 0.49 | 22.6-26.7 g |
| `session1/session1.bin` | 10.68, 11.13, 11.60 | 0.45, 0.47 | 23.3-26.8 g |
| `session2/session2.bin` | 33.58, 34.23, 34.86 | 0.65, 0.63 | 22.5-23.3 g |

What a tap looks like:

- Every tap saturates the 16 g range on several axes and rings for about 30 ms. The gyroscope spikes to 500-2000 dps only at the impact.
- Just before the impact the foot swings down onto the pick, and \|a\| drops to 0.2-0.4 g.
- The rhythm is steady. Between the taps the skate barely turns: 82-106 dps on average, bias removed.

The rule:

- An impact is a sample of at least 12 g after 60 ms without one, so one ringing tap counts once.
- The taps are 0.3 to 0.9 s apart, and the longer gap is at most 1.4 times the shorter.
- For 0.5 s before the first tap there is no other impact (\|a\| under 6 g) and the mean rotation stays under 200 dps. The real taps read 46-91 dps there, because the skater gets ready.
- Between the taps the mean rotation stays under 150 dps. At 250 dps the pushes of session 3-4-5 already pass as taps.
- After the third tap the skate stays calm for 0.5 s, under the same 6 g and 200 dps. A fourth impact in that half second cancels the sequence.
- The training starts at the end of that half second, 0.56 s after the third tap.

The taps that end a training reach the metrics before the detector confirms them, half a second after the third. The first tap is a set-down, so it can confirm the lift-off before the taps as a stride. When the taps end a training, the engine takes out the strides confirmed by a set-down from 0.1 s before the first tap on (`Engine::dropStridesFrom`). It goes by the set-down, not by the lift-off, which comes before the taps. The M4 passes that sample to the M7 in `tapCut`. The taps never looked like a jump, a spin, a fall or a pause.

The calm window before the first tap matters. The on-ice checklist has "three toe stops without turning" in the middle of the session. Those come out of a glide, so the skate turns and hits before them, and they do not pass. On the 11 real logs the detector finds the three sequences above and nothing else: no push, jump, spin, fall or toe stop.

The old detector found none of the real taps. It had no dead time after an impact, so a ringing tap counted as two taps too close together. It also wanted the skate perfectly still (spread of \|a\| under 0.05 g) before and after, while the real taps read 0.45-1.1 g.

`python3 tools/check_taps.py` builds the detector and the metrics engine on the computer and runs them on every log in `log/`:

- The detector must find the reference taps at 37.14 s of `log/RealLogs/TestSession1/session3/session 1-2.bin`, the taps at 11.60 s of session1 and at 34.86 s of session2, and nothing else.
- `tools/training_sim.cpp` runs each real log as one training with the end by taps on, as the board does. On the 11 logs the end never fires by mistake.
- With each of the three real tap sequences appended to each log (33 cases), the end fires on them, and the report is the same as without them.

Run it after every change to the detector or to the engine.
