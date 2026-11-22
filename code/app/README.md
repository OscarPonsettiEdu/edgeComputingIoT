# IceSense app

The app is the training firmware for the Portenta H7. It replaces `code/logger`. The board stores a training report, not a raw log. The phone page runs on the M7, the same way the logger page does, and is online as soon as the board powers on. On the ice the Wi-Fi is off. Three toe taps end the training and bring the page back with the results.

## Cycle

```mermaid
stateDiagram-v2
  [*] --> Ready: power on
  Ready --> Training: Start training
  Training --> Results: three toe taps
  Results --> Training: New training session
  Ready --> [*]: power off
  Results --> [*]: power off
  Ready --> Ready: reboot
  Results --> Ready: reboot

  Ready: Wi-Fi and page on, metrics empty
  Training: Wi-Fi off, M4 reads the IMU, M7 wakes to compute
  Results: Wi-Fi and page back on, report shown
```

1. **Power on.** The M7 brings up the `IceSense` access point and serves the page at `http://192.168.4.1`. Every metric is shown empty.
2. **Start training.** The page warns that the Wi-Fi is about to turn off and that the training has started. Then the M7 shuts the radio down.
3. **Training.** The M4 samples the MPU-6886 at 500 Hz. The M7 sleeps and wakes only when the M4 has a stretch of data to process. It updates the metrics and writes the report to flash.
4. **Three toe taps.** The M4 detects them and wakes the M7. The M7 closes the report and turns the Wi-Fi and the page back on. The page shows the results.
5. **New training session.** The old report is deleted and the cycle restarts from step 2.

```mermaid
sequenceDiagram
  participant P as Phone
  participant M7
  participant M4
  participant F as QSPI flash
  P->>M7: Start training
  M7-->>P: "Wi-Fi turns off, training started"
  M7->>M7: Wi-Fi off, sleep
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

## Page

The page reuses the logo, the style and the status bar of the logger page.

**Kept:** the board info (M4 and M7 on/off, current activity), the reboot button and the small gyroscope feed.

**Added:** the training metrics, a Start training button, a New training session button, and a power-off button.

**Removed:** everything about the log file: the log minutes, the rate, stop, download and delete of `session.bin`.

The metrics are the eight in `docs/IceSense/piano_progetto_portenta_h7.tex`:

| # | Metric |
| --- | --- |
| 1 | Active and still time |
| 2 | Push cadence of the instrumented skate |
| 3 | Spin detection, duration, turns and rpm |
| 4 | Jump count |
| 5 | Landing quality (experimental) |
| 6 | Flight time and jump height |
| 7 | Turns per jump (experimental) |
| 8 | Consistency and fatigue index (suspended) |

## Sampling

The app samples at 500 Hz. At that rate the gyroscope bandwidth is 176 Hz, the same setting used at 1000 Hz, and the accelerometer bandwidth is 218 Hz. Every metric fits in that band. The 50 Hz high-pass that finds blade contact (impact sharpness, skate airtime) still has room up to 218 Hz.

250 Hz is the lowest rate that still leaves a band above 50 Hz (accelerometer bandwidth 99 Hz). At 100 Hz the accelerometer filter stops at 45 Hz, so that high-pass has nothing left to measure.

## The report

The M7 updates the report while the training runs. It keeps running totals and one record per event (spin, jump, fall), not the samples. The report survives a power loss, and the page reads it after the three taps. A new training session deletes it.

### Active and still

Every 2 s window is active or still. A window is still when the spread of |a| stays under 0.05 g and the mean rotation stays under 11 dps. A window where every gyro axis is steady enough to update the bias also counts as still, so a wrong starting bias cannot hide a stop. Ten seconds of still windows in a row make a pause.

A glide without pushes keeps |a| flat, but the skate still turns. Standing on the ice stays at 3-8 dps. The glide between the pushes and the toe stops in session 3-4-5 turns at 14-50 dps, and the old 50 dps limit counted it as a pause. The checklist has two still steps, step 1 in log 1-2 and step 5 in log 3-4-5. Both are found: 38-54 s, and 104 s to the end of the log. The pauses on the 11 logs do not change between 8 and 15 dps, so 11 sits in the middle. The recaps do not mark pauses, so active time is not yet checked against a timed reference.

### Landing quality

The landing index is the spread of the rotation in the second after the landing, from 0.4 s to 1 s, in dps. A clean landing checks the rotation and glides out on one edge, so the rotation settles. In a combination the window stops before the next takeoff. In the session 1 and 2 notes the two-footed waltz (session 1, 0:18) and the bad flip (session 2, 4:10) have the two highest values of 40 jumps. The old index, the count of impacts after the landing, ranked them among the cleanest. There is no threshold yet, because only one bad landing is annotated for sure.

Each case has its own scale. On single jumps outside a combination, clean case A landings stay at 30-74 dps (9 jumps) and clean case B landings at 36-139 dps (24 jumps). The two annotated bad landings are case B, at 200 and 328 dps. The page draws each jump against the clean range of its own case.

A combination cuts the window to 0.32-0.36 s, and that window holds the wind-up of the next jump. The report stores the window length (`land_win_s`) and the page fades those jumps as not comparable. In session 2 the loops at 4:24, 4:32 and 4:45 read 150-183 dps with a full window, more than twice the single loops. On video only the 4:24 loop (183 dps) lands badly; the 4:32 and 4:45 loops (150-156 dps) are clean. So loops in a combination settle higher than single loops, and 27 dps between one bad and two clean landings is too little for a threshold. The salchows of session 3 log 8 (134-139 dps) are clean on video, the top of the case B range.

The consistency and fatigue index (metric 8) is suspended until the landing index has a threshold. The report still stores it, and the page does not show it.

### Pushes

The sensor sees only the pushes of the skate it is mounted on. In session 3 (log 3-4-5) it counts 5-6, 6 and 9 pushes where the notes count about 10, 10 and 14 with both feet. The report keeps the measured count of the instrumented skate. Doubling it is not reliable: feet do not always alternate (crossovers, two pushes on the same foot), and even on the session 3 stretches it is 20-30% off.

The report also keeps the pushes in 10 s buckets from the start (`cadence`), for the chart on the page. 180 buckets hold 30 min; after that, pairs merge and the bucket grows to 20 s, then 40 s, so any training fits. The last bucket ends at `dur_s`. This replaces the pushes of the last 10 s, which in a closed report only described the stop before the three taps.

### Turns per jump

Case A only. The sensor is on the left skate, the landing foot of a skater who turns clockwise. Flight turns are 0.50-0.64 on loops and 0.50-0.62 on toe loops, at 96-113 rpm; the fastest spins peak at 146 rpm.

The turns before takeoff (0.8 s on the ice) include the entry, for example the three turn before a toe loop, so they are not part of the jump.

### Jumps and falls

The rules are checked against the session 3 videos (`tools/session3.json`) and the session 1 and 2 notes in `log/firstRealLog/session*/sessionRecup.txt`. Every threshold sits in the middle of the range where all three sessions stay right.

- A landing is a sharp impact above 6 g. The centripetal |a| of a spin also passes 6 g, but with no high-frequency content, so it does not count.
- The instrumented skate must be off the ice for at least 0.15 s before the landing. Putting a foot down after a spin or a turn is not a jump.
- The body must rotate in the 0.8 s before the landing. Case A needs at least 320°: singles turn 370° or more there, and strokes reach 250°. Case B needs at least 200°: a waltz is half a turn, and a bad takeoff still reached 229°. Strokes with the free foot up that long stay under 175°.
- Impacts closer than 1.5 s are one jump. The landing is the impact that follows the airtime, not the takeoff hit or the run-out.
- A combination (waltz + loop, waltz + loop + loop) counts every jump: a landing whose own flight starts at least 0.3 s after the previous landing is a new jump, even inside 1.5 s.
- No jump is counted from 0.5 s before a spin to 4 s after it. A jump that falls inside a rotation still building up waits until that rotation either becomes a spin or stops.
- **Case A** (loop, toe loop): the skate is off the ice for 0.65 s at most, so it took off last. The flight starts where the jump rotation starts. On video, a loop of 0.29–0.30 s comes out at 0.29–0.32 s. A toe loop is told apart by the skate airtime: 0.37-0.49 s against 0.18-0.26 s on a loop, because the skate leaves first and the toe pick of the other skate leaves last. Its flight starts at the dip of the rotation right after the skate leaves, when the pick lets go. On video the toe loop of log 7 at 48.55 s flies 0.29 s and comes out at 0.29 s; the rotation start gave 0.46 s and twice the height. The four toe loops of sessions 2 and 3 now fly 0.29-0.33 s, like the loops. The height is shown only for flights between 0.1 and 0.65 s.
- **Case B** (waltz, salchow): the skate is off the ice for 0.8–1.4 s, because it was already in the air before the takeoff. The takeoff happens on the other skate, so flight, height and turns are not measured. The report keeps the skate airtime.
- **Spins** start above 360 dps and need 1 s above 415 dps. Once a run is a spin it lasts until the rotation drops below 290 dps, because sit spins slow down to 280-350 dps before the exit. On 21 spins from the three recaps the duration error is 0.45 s.
- **Spin turns** add up the rotation in 1 s blocks, about one turn each, because the spin axis drifts in the skate frame. On ten spins with counted turns the mean error is 0.55 turns.
- **Fall**: after the impact the skate lies on its side, more than 55° from its usual up direction, for most of the next 1.5 s. A fall is stored apart and is not a jump.

Three session 2 jumps cannot be checked, because they are off camera: a case B jump 1 s before the 4:32 loop (log 295.6 s), and two case B jumps after the last salchow (log 349.3 and 355.9 s). Neither the notes nor the video confirm or rule them out.

## End signal: three toe taps

The cleanest example is `log/firstRealLog/session1/session1.bin`, a logger recording at 1000 Hz. The app samples at 500 Hz. A tap that stays above 3 g for about 30 ms is still about 15 samples, so the same spacing applies.

| Tap | Time | Peak of \|a\| |
| --- | --- | --- |
| 1 | 10.68 s | 26.8 g |
| 2 | 11.13 s | 26.4 g |
| 3 | 11.60 s | 23.8 g |

- The taps are 0.45 to 0.48 s apart.
- \|a\| stays above 3 g for about 30 ms per tap.
- Around each tap the mean \|ω\| is about 100 dps. The gyroscope spikes on impact, up to about 1100 dps for a few milliseconds.
- Before and after, the skate is still: \|a\| is about 1.07 g.

The opening of session 3 (`session3/session 1-2.bin`) also has taps, but they are weaker (16 to 23 g) and less regular. The thresholds have to be tuned on both.

Starting rule, to be tuned:

- Three impacts above about 12 g within 2 s, each 0.3 to 0.8 s after the previous one.
- Low rotation between impacts, ignoring the spike at each impact.
- The skater is still for about 1 s before the first tap and after the last one.

The stillness check matters. The on-ice checklist has "three toe stops without turning" in the middle of the session. Those come out of a glide, so the skate is moving before them, and they must not end the training.

Only the M7 can turn the radio back on, because the Wi-Fi stack runs on that core. The M4 detects the taps and wakes the M7.
