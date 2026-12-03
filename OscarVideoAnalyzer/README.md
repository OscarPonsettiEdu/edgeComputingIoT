# Oscar Video Analyzer

From a skating video to a reviewed session recap. The analyzer finds the candidate jumps, spins and pauses in the video and listens for the element names said near the phone. You then review each point in the browser, frame by frame. It was used to label the skating videos of the IceSense test sessions, the reference the board's metrics were checked against.

<img src="docs/review.png" width="100%" alt="Reviewing a jump frame by frame">

## Start

```bash
./run.command        # or double-click it in the Finder
```

It needs a Mac with Apple Silicon (M1 or later), and internet on the first start. The first start installs what is missing and asks before Homebrew. That takes a few minutes and about 2 GB. Later starts open in a few seconds.

| Installs | Why |
| --- | --- |
| Homebrew | only if ffmpeg or Python 3.11–3.13 is missing |
| ffmpeg | voice step, slow-motion copy, exact frame rate (`ffprobe`) |
| Python 3.13 | macOS ships 3.9, too old |
| `.venv` from `requirements.txt` | YOLO11 pose and Whisper, about 1 GB. The Whisper model (1.6 GB) comes with the first analysis |

## From video to recap

<p align="center">
<img src="docs/home.jpg" width="49%" alt="Choose a video">
<img src="docs/pick.jpg" width="49%" alt="Click the skater">
</p>

1. **Choose a video** in the Finder, or paste its path. Recent videos reopen where you left them.
2. **Click the skater** at a moment where she is upright and whole. The green box confirms it. She is then followed by the colours of her clothes and her position, so other people on the ice are ignored.
3. **Analysis**, on the Apple GPU: about 2 min per minute of video for the pose, then 10 s per minute for the voice. The result is kept, so it runs once per video.
4. **Review.** Every point found sits on the timeline, one lane per kind. For each one:
   - `Y` real or `N` not real, then the element: Loop, Toe loop, Waltz, Salchow, Upright spin, Sit spin, Fall, Pause, Toe taps, Strides, Other;
   - jumps: `S` on the last frame on the ice, `D` on the first frame back. Flight time and height are computed;
   - spins: `S` and `D` on the first and last frame, plus the revolutions counted by eye;
   - `A` adds a point the analyzer missed. Each point is a clip: drag its edges to resize it, its middle to move it.
5. **Export analysis** gives `<video>-analysis.txt` (summary and timeline) and, with **JSON**, the same data for scripts.

Every change is saved at once in `videos/<video name>.oscar/`, next to the app and not in git. The videos stay where they are.

## Keys

| Key | Action | Key | Action |
| --- | --- | --- | --- |
| `↑` `↓` | previous / next point | `Y` `N` | real / not real |
| `Space` | play / pause | `S` `D` | takeoff / landing (spin: start / end) |
| `←` `→` | one frame (`⇧`: ten) | `A` | add a point here |
| `R` / `L` | replay / loop the point | `Z`, click | zoom the video 1×, 2×, 3× |
| `+` `−`, pinch | zoom the strip, ±0.25 to ±8 s | drag, scroll | scrub the timelines |

## Slow-motion videos

A phone slow-motion video (Samsung at 240 fps, for example) is stored slowed down: 240 frames per real second, played at 30. The analyzer reads the capture rate (`com.android.capture.fps`) and, on the first opening, writes `realtime.mp4`: the same frames, none dropped or re-encoded, with their real times and the audio at real speed. Flight times are then measured at 240 fps. Do not export the video from the phone first: the normal-speed export keeps one frame in eight.

## Voice

The person filming says the element close to the phone just before the skater does it: "loop", "toe loop", "waltz", "salchow", "trottola in piedi", "trottola seduta", in Italian or English.

- Only the stretches where a nearby voice stands 8 dB above the rink are sent to Whisper, and only skating words are kept. On rink noise Whisper invents sentences.
- A name goes to the first candidate in the next 8 s, so `Y` confirms it with the element already set. A name with no candidate becomes a point of its own in the **Voice** lane.
- Test: names spoken by the Mac voices, mixed 12 dB above the rink of session 1, gave 5 of 7. Quieter names are missed, so speak up.

## How far to trust it

On session 1 of the first on-ice test (about 120 fps, skater 60–150 px tall):

| | Result |
| --- | --- |
| Spins | 5 of 5, right type (upright or sit), one false spin. Revolutions 1–2 too many: they include entry and exit |
| Jumps | 20 candidates for 13 real jumps, 12 covered. The jump type is yours to choose |

The bigger the skater in the frame, the better the pose and the candidates.

## Files

| Path | What it does |
| --- | --- |
| `run.command` | installs on the first start, then starts the app |
| `requirements.txt` | Python package versions the app was tested with |
| `app.py` | local web server: video, analysis job, review state, export |
| `analyzer/pose.py` | body pose of every person (YOLO11 pose) and their clothing colours |
| `analyzer/detect.py` | follows the skater, finds spins, jump candidates and pauses |
| `analyzer/voice.py` | spoken names: speech stretches, Whisper, skating words, link to the candidates |
| `web/` | the page |
| `docs/` | the screenshots above |
