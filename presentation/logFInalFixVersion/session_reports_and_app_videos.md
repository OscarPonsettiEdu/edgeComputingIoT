# Session reports and web app videos

For every real session on the ice: the report of the final engine (`code/app/lib`, as on `main`) and the web app recorded while it updates live, to show next to the skating videos in the presentation.

## What is in each folder

Each folder is named after the matching skating video.

| File | Contents |
| --- | --- |
| `report.json` | The full report, as the page downloads it from the board |
| `app_phone.mp4` | The web app live, phone layout (390 points wide, at 2×: 780 px) |
| `app_desktop.mp4` | The web app live, computer layout (1280 points wide, at 1.5×: 1920 px) |
| `note.txt` | Alignment with the skating video and, for every event, when it happens and when it appears in the app |
| `live.json` | The data the page receives live, to make the videos again. Not in git: `prepare` makes it again |

## How to read the app videos

- **Whole page:** each video is as tall as the page at its longest, so every card is visible at once, without scrolling. The height changes from session to session: in session6_full the phone is 780×7880 and the computer 1920×3186. In the presentation, crop the part you need. "Every jump" stays closed on the first 6 jumps, as when the page opens.
- **Time:** second 0 of the app video is second 0 of the log. At the end the results stay on screen for 8 s.
- **Start and end:** the engine runs as on the board with the sensor. Where the log opens with the three taps, the training starts after them (Start pressed before); the three end taps close the training.
- **Event delay:** an event appears in the app when the engine confirms it: a jump about 2.5 s after the landing, a spin when it ends. `note.txt` has both times.
- **Audio:** the double beep and the app voice, at the moment the page announces them. "Start training signal received" at the start, because the page was waiting for the taps; "Stop training signal received" when the three taps close the training. The voice is the English Mac voice (Samantha).

## Sessions

| Folder | Log | Skating video | Duration | Jumps | Spins | Falls | Pauses | Strides |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| `TestSession1/session1` | `session1.bin` | `session1.mp4` | 98 s | 4 | 4 | 0 | 0 | 11 |
| `TestSession1/session2` | `session2.bin` | `session2.mp4` | 396 s | 19 | 5 | 0 | 1 | 53 |
| `TestSession1/session3(1-2)` | `session 1-2.bin` | `session3(1-2).mp4` | 66 s | 0 | 0 | 0 | 1 | 5 |
| `TestSession1/Session3(3-4-5)` | `session3-4-5.bin` | `Session3(3-4-5).mp4` | 116 s | 0 | 0 | 0 | 1 | 28 |
| `TestSession1/Session3(6)` | `session6.bin` | `Session3(6).mp4` | 141 s | 0 | 5 | 1 | 0 | 8 |
| `TestSession1/Session3(7)` | `session7.bin` | `Session3(7).mp4` | 67 s | 4 | 0 | 0 | 0 | 11 |
| `TestSession1/Session3(8)` | `session8.bin` | `Session3(8).mp4` | 60 s | 4 | 0 | 0 | 0 | 10 |
| `TestSession1/Session3(9)` | `session9.bin` | `Session3(9).mp4` | 41 s | 6 | 0 | 0 | 0 | 5 |
| `TestSession1/Session3(10)` | `session10+2loop+salcokw.bin` | `Session3(10).mp4` | 107 s | 4 | 0 | 0 | 0 | 20 |
| `TestSession1/Session3(11)` | `session 11 extra spin.bin` | `Session3(11).mp4` | 70 s | 0 | 4 | 0 | 0 | 5 |
| `TestSession1/Session3(12)` | `session12.bin` | `Session3(12).mp4` | 61 s | 0 | 3 | 0 | 0 | 2 |
| `TestSession2/session1_1-4 (icesense-32)` | `icesense-32-raw.bin` | `session1_1_135709.mp4`, `session1_2_135752.mp4`, `session1_3_135817.mp4`, `session1_4_end_140041.mp4` | 225 s | 5 | 2 | 0 | 0 | 33 |
| `TestSession2/session2_1-2 (icesense-33)` | `icesense-33-raw.bin` | `session2_1_start_140131.mp4`, `session2_2_140359.mp4` | 186 s | 2 | 1 | 0 | 1 | 21 |
| `TestSession2/session3_140638 (icesense-34)` | `icesense-34-raw.bin` | `session3_140638.mp4` | 205 s | 8 | 0 | 1 | 0 | 33 |
| `TestSession2/session4_crab_141957` | `session 4 crab.bin` | `session4_crab_141957.mp4` | 39 s | 0 | 0 | 0 | 0 | 8 |
| `TestSession2/session5_fake_waltz_142553` | `fake waltz session 5.bin` | `session5_fake_waltz_142553.mp4` | 39 s | 0 | 0 | 0 | 0 | 3 |
| `TestSession2/session6_full_143210` | `session6.bin` | `session6_full_143210.mp4` | 885 s | 18 | 7 | 1 | 2 | 143 |

The alignment with the skating videos is in the `note.txt` of each folder:

- **TestSession2:** measured (`log/RealLogs/TestSession2/video_comparison.md`).
- **TestSession1, session2 and Session3(6)–(12):** approximate, ±1 s, to be checked again.
- **TestSession1 session1 and Session3(3-4-5), TestSession2 crab and fake waltz:** never measured. The note says what to align on.

## Make everything again

It needs a Mac with Chrome and ffmpeg.

```sh
python3 _tools/make_presentation.py prepare   # reports, live.json and notes, a few seconds
python3 _tools/make_presentation.py record    # the videos, in real time; WORKERS=3 makes 3 at a time
```

`record` skips the videos already there: `FORCE=1` makes them again. The tools in `_tools/` are `live_replay.cpp`, built with the repo libraries, and the script that serves the page and records it.
