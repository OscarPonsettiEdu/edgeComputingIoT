# Oscar Video Analyzer

From a skating video to a reviewed session recap. The analyzer finds the candidate spins, jumps and pauses, and listens for the element names said near the phone. You review each one in the browser, mark takeoff and landing frame by frame, add what it missed, and export the analysis.

## Start

Double-click `run.command`, or run `./run.command` from the terminal. The browser opens on the app. Everything else happens in the page.

It needs a Mac with Apple Silicon (M1 or later) and an internet connection on the first start. Nothing else has to be installed by hand: the first start installs what is missing, in this order.

1. **Homebrew**, only if ffmpeg or Python 3.11–3.13 is missing and Homebrew is not there. It asks first, and the Homebrew installer asks for the Mac password.
2. **ffmpeg** (`brew install ffmpeg`). The voice step and the slow-motion copy use it, and `ffprobe` gives the exact frame rate.
3. **Python 3.13** (`brew install python@3.13`), if there is no Python 3.11, 3.12 or 3.13. The `python3` that comes with macOS (3.9) is too old.
4. **The Python packages** in `.venv`, at the versions in `requirements.txt`: the pose model and Whisper, about 1 GB.

All together a few minutes, about 2 GB. The first analysis also downloads the Whisper model, about 1.6 GB. Later starts open in a few seconds.

## Use

1. **Choose a video.** The button opens the Finder, or you can paste the path. Recent videos are listed below and reopen where you left them.
2. **Click the skater.** Move to a moment where she is clearly visible, upright and whole, and click on her. A green box confirms the pick. The analyzer follows her by the colours of her clothes and by her position, so other people on the ice are ignored.
3. **Analysis.** It runs on the Mac (Apple GPU), with a progress bar and the time left: about 2 minutes per minute of video for the pose, then about 10 s per minute for the voice. The result is kept, so opening the video again skips this step.
4. **Review.** The timeline at the bottom shows every point found, one lane per kind. The strip above it zooms on ±2 s around the playhead, with the takeoff and landing marks; `+` `−` or a pinch on it zoom from ±0.25 s to ±8 s. Drag either one to scrub, scroll on them to move by frames. For each point:
   - `Y` real, `N` not real
   - choose the element: Loop, Toe loop, Waltz, Salchow, Upright spin, Sit spin, Fall, Pause, Toe taps, Strides, Other
   - jumps: `S` on the last frame on the ice, `D` on the first frame back on the ice. Flight time and height are computed
   - spins: `S` and `D` on the first and last frame, and the revolutions counted on the video
   - a note, if needed
   - `A` adds a point the analyzer missed
   - every block is a clip, as in a video editor: drag an edge to lengthen or shorten it, drag the middle to move it. The edges are the takeoff and landing (spin: start and end), snapped to frames, and the video shows the frame under the edge while you drag. On the strip every block can be dragged; on the overview timeline, the selected one
5. **Export analysis.** The button downloads `<video>-analysis.txt`, with a summary and the timeline, and `JSON` downloads the same data for scripts. Both are also saved in `videos/<video name>.oscar/`.

Every change is saved at once. The work for a video lives in `videos/<video name>.oscar/`, next to the app, and is not in git. The videos stay where they are.

## Slow-motion videos

A phone Slow motion video (Samsung at 240 fps, for example) is stored slowed down: 240 frames for every real second, played at 30 per second, and the audio slowed as much. The analyzer reads the capture rate from the file (`com.android.capture.fps`) and, when the video is slowed, makes `realtime.mp4` in the work folder on the first opening: the same frames, none dropped and nothing re-encoded, with their real times, and the audio at its real speed. Everything then works on that copy, at 240 fps, so flight times and frames are real. The original stays as it is. Export from the phone is not needed, and not wanted: the phone's normal-speed export keeps one frame in eight.

## Voice

Whoever films says the element out loud, close to the phone, just before the skater does it: "loop", "toe loop", "waltz", "salchow", "trottola in piedi", "trottola seduta". Italian or English both work.

- The analyzer finds the short stretches where a voice near the microphone stands at least 8 dB above the rink, and has Whisper transcribe only those. Only skating words are kept: on rink noise Whisper also invents sentences, and those are dropped.
- A name goes to the first matching candidate in the next 8 s. That point shows the name, and `Y` confirms it with that element already set.
- A name with no candidate after it becomes a point of its own in the **Voice** lane, so a jump the pose missed still gets looked at.

Tested by mixing names spoken by the Mac voices into the session 1 audio, 12 dB above the rink: 5 of 7 found. Names spoken more quietly than that are missed: the person filming must speak up.

## Keys

| Key | Action |
| --- | --- |
| `↑` `↓` | previous / next point (the video starts 1 s before it) |
| `Space` | play / pause |
| `←` `→` | one frame; with `⇧`, ten frames |
| `Y` / `N` | real / not real |
| `S` / `D` | takeoff / landing (spin: start / end) |
| `A` | add a point here |
| drag a block | edges resize it, the middle moves it |
| `R` | replay the point, `L` loop it |
| `Z` or click on the video | zoom 1×, 2×, 3× |
| `+` `−`, or pinch on the strip | zoom the strip |

## How far to trust it

Tested on session 1 of the first on-ice test (about 120 fps, skater 60–150 px tall in the frame):

- **Spins:** 5 of 5, each with the right type (upright or sit), plus one false spin. Detected revolutions are 1–2 more than counted by eye, because they include the entry and the exit.
- **Jumps:** 20 candidates for 13 real jumps, 12 of them covered. The analyzer does not tell the jump type: you choose it.
- The bigger the skater is in the frame, the better the pose and the candidates.

## Files

| Path | What it does |
| --- | --- |
| `run.command` | Installs on the first start, then starts the app |
| `requirements.txt` | The Python package versions the app was tested with |
| `app.py` | Local web server: video, analysis job, review state, export |
| `analyzer/pose.py` | Body pose of every person (YOLO11 pose) and their clothing colours |
| `analyzer/detect.py` | Follows the skater, finds spins, jump candidates and pauses |
| `analyzer/voice.py` | Spoken element names: speech stretches, Whisper, skating words, link to the candidates |
| `web/` | The page |
