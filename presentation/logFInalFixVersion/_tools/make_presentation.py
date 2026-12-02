#!/usr/bin/env python3
"""Reports and live web-app videos of every real session, for the presentation.

For each log under log/RealLogs it runs the firmware engine on the Mac the way
the sensor board runs it on the ice (live_replay), and writes in its own folder,
named after the session video:

  report.json   the full report, as the page downloads it from the board
  live.json     what the page sees live: summaries every 0.4 s, events when confirmed
  note.txt      the session, how it lines up with the skating video, the events
  app_phone.mp4 / app_desktop.mp4   the web app recorded live, second 0 = log second 0

  python3 make_presentation.py prepare            engine only: reports, live.json, notes
  python3 make_presentation.py record [names…]    the videos (real time), WORKERS at a time (3)
"""

from __future__ import annotations

import json
import shutil
import struct
import subprocess
import sys
import threading
import time
from concurrent.futures import ProcessPoolExecutor
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE.parent
REPO = OUT.parents[1]
LOGS = REPO / "log" / "RealLogs"
APP = REPO / "code" / "app"
WEB = APP / "web"
BIN = HERE / "live_replay"
RATE = 500
HOLD_S = 8.0  # the results stay on screen this long at the end

V1 = "log/RealLogs/videoPattinaggioTestSession1"
V2 = "log/RealLogs/videoPattinaggioTestSession2/normal"

# folder, log, videos, wait (training starts after the taps), alignment note
SESSIONS = [
    ("TestSession1/session1", "TestSession1/session1/session1.bin", [f"{V1}/session1.mp4"], True,
     "Allineamento col video non misurato. Nel log il terzo colpo di start è a 11.60 s: allinea sui tre colpi."),
    ("TestSession1/session2", "TestSession1/session2/session2.bin", [f"{V1}/session2.mp4"], True,
     "Circa: tempo log = tempo video + 26 s (colpi di start a 33.6-34.9 s del log, a 0:08 del video). Da riverificare."),
    ("TestSession1/session3(1-2)", "TestSession1/session3/session 1-2.bin", [f"{V1}/session3(1-2).mp4"], True,
     "tempo log = tempo video + 31.1 s (terzo colpo a 37.14 s del log, a 0:05 del video, confermato)."),
    ("TestSession1/Session3(3-4-5)", "TestSession1/session3/session3-4-5.bin", [f"{V1}/Session3(3-4-5).mp4"], False,
     "Allineamento col video non misurato."),
    ("TestSession1/Session3(6)", "TestSession1/session3/session6.bin", [f"{V1}/Session3(6).mp4"], False,
     "Circa: tempo log = tempo video + 10.4 s. Da riverificare (la caduta nel log è a 88.7-91.8 s)."),
    ("TestSession1/Session3(7)", "TestSession1/session3/session7.bin", [f"{V1}/Session3(7).mp4"], False,
     "Circa: tempo log = tempo video + 12.5 s (±1 s). Da riverificare."),
    ("TestSession1/Session3(8)", "TestSession1/session3/session8.bin", [f"{V1}/Session3(8).mp4"], False,
     "Circa: tempo log = tempo video + 14.9 s (±1 s). Da riverificare."),
    ("TestSession1/Session3(9)", "TestSession1/session3/session9.bin", [f"{V1}/Session3(9).mp4"], False,
     "Circa: tempo log = tempo video + 3.35 s. Da riverificare."),
    ("TestSession1/Session3(10)", "TestSession1/session3/session10+2loop+salcokw.bin", [f"{V1}/Session3(10).mp4"], False,
     "Circa: tempo log = tempo video + 4.5 s (±1 s). Da riverificare."),
    ("TestSession1/Session3(11)", "TestSession1/session3/session 11 extra spin.bin", [f"{V1}/Session3(11).mp4"], False,
     "Circa: tempo log = tempo video + 4.5 s. Da riverificare."),
    ("TestSession1/Session3(12)", "TestSession1/session3/session12.bin", [f"{V1}/Session3(12).mp4"], False,
     "Circa: tempo log = tempo video + 3.7 s (±1 s). Da riverificare."),
    ("TestSession2/session1_1-4 (icesense-32)", "TestSession2/logs/icesense-32-raw.bin",
     [f"{V2}/session1_1_135709.mp4", f"{V2}/session1_2_135752.mp4", f"{V2}/session1_3_135817.mp4",
      f"{V2}/session1_4_fine_140041.mp4"], False,
     "tempo log = tempo di session1_3 + 77.4 s. Il log parte dopo i colpi di start (log grezzo della scheda) "
     "e finisce sui colpi di fine."),
    ("TestSession2/session2_1-2 (icesense-33)", "TestSession2/logs/icesense-33-raw.bin",
     [f"{V2}/session2_1_start_140131.mp4", f"{V2}/session2_2_140359.mp4"], False,
     "tempo log = tempo di session2_2 + 142.8 s (il loop è a 0:11.8 di session2_2). Il log parte dopo i colpi "
     "di start e finisce sui colpi di fine."),
    ("TestSession2/session3_140638 (icesense-34)", "TestSession2/logs/icesense-34-raw.bin",
     [f"{V2}/session3_140638.mp4"], False,
     "tempo log = tempo video - 13.5 s. Il log parte dopo i colpi di start e finisce sui colpi di fine."),
    ("TestSession2/session4_granchio_141957", "TestSession2/logs/session 4 granchio.bin",
     [f"{V2}/session4_granchio_141957.mp4"], False, "Allineamento col video non misurato. Finisce sui colpi di fine."),
    ("TestSession2/session5_waltz_falso_142553", "TestSession2/logs/wlatz falso session 5 .bin",
     [f"{V2}/session5_waltz_falso_142553.mp4"], False, "Allineamento col video non misurato."),
    ("TestSession2/session6_completa_143210", "TestSession2/logs/session6.bin",
     [f"{V2}/session6_completa_143210.mp4"], False,
     "tempo log = tempo video - 1.0 s. Finisce sui colpi di fine (14:38 del video). Minuti del piano in "
     "log/RealLogs/TestSession2/confronto_video.md."),
]

# tempo log = tempo del video (clip) + X, where it is known
OFFSETS = {
    "TestSession1/session2": ("session2.mp4", 26.0),
    "TestSession1/session3(1-2)": ("session3(1-2).mp4", 31.1),
    "TestSession1/Session3(6)": ("Session3(6).mp4", 10.4),
    "TestSession1/Session3(7)": ("Session3(7).mp4", 12.5),
    "TestSession1/Session3(8)": ("Session3(8).mp4", 14.9),
    "TestSession1/Session3(9)": ("Session3(9).mp4", 3.35),
    "TestSession1/Session3(10)": ("Session3(10).mp4", 4.5),
    "TestSession1/Session3(11)": ("Session3(11).mp4", 4.5),
    "TestSession1/Session3(12)": ("Session3(12).mp4", 3.7),
    "TestSession2/session1_1-4 (icesense-32)": ("session1_3", 77.4),
    "TestSession2/session2_1-2 (icesense-33)": ("session2_2", 142.8),
    "TestSession2/session3_140638 (icesense-34)": ("session3_140638.mp4", -13.5),
    "TestSession2/session6_completa_143210": ("session6_completa_143210.mp4", -1.0),
}

KIND_NAME = {"p": "pausa", "s": "trottola", "j": "salto", "f": "caduta"}


def samples_500(path: Path) -> bytes:
    blob = path.read_bytes()
    odr = struct.unpack_from("<H", blob, 12)[0]
    stride = odr // RATE
    body = blob[64:]
    n = len(body) // 12
    return b"".join(body[i * 12 : i * 12 + 12] for i in range(0, n, stride))


def build_tool() -> None:
    lib = APP / "lib"
    if BIN.exists() and BIN.stat().st_mtime > max(p.stat().st_mtime for p in lib.rglob("*.*")):
        return
    cxx = shutil.which("c++") or shutil.which("clang++")
    subprocess.run([cxx, "-std=c++17", "-O2", f"-I{lib / 'icesense_tap/include'}",
                    f"-I{lib / 'icesense_metrics/include'}", str(HERE / "live_replay.cpp"),
                    str(lib / "icesense_tap/src/tap.cpp"), str(lib / "icesense_metrics/src/engine.cpp"),
                    "-o", str(BIN)], check=True)


def run_engine(raw: bytes, wait: bool, sid: int) -> dict:
    tmp = HERE / f".case{sid}.raw"
    tmp.write_bytes(raw)
    out = subprocess.run([str(BIN), str(tmp), "1" if wait else "0", "1", str(sid)], check=True,
                         capture_output=True, text=True).stdout
    tmp.unlink()
    live = {"samples": len(raw) // 12, "start": None, "end": None, "ended_by": None, "snaps": [], "events": []}
    full = None
    for line in out.splitlines():
        word, _, rest = line.partition(" ")
        if word == "START":
            live["start"] = int(rest)
        elif word == "SNAP":
            at, _, js = rest.partition(" ")
            live["snaps"].append([int(at), json.loads(js)])
        elif word == "EV":
            at, _, js = rest.partition(" ")
            live["events"].append([int(at), json.loads(js)])
        elif word == "END":
            at, how = rest.split()
            live["end"], live["ended_by"] = int(at), how
        elif word == "FULL":
            full = json.loads(rest)
    return {"live": live, "full": full}


def mmss(t: float) -> str:
    return f"{int(t // 60)}:{t - 60 * int(t // 60):04.1f}"


def describe(e: dict) -> str:
    k = e["k"]
    if k == "j":
        what = e.get("type", "?")
        if e.get("case") == "A" and e.get("height_ok"):
            what += f", {e.get('height_cm', 0):.1f} cm, volo {e.get('flight_s', 0):.2f} s"
        return f"salto {what}"
    if k == "s":
        return f"trottola {e.get('type', '?')}, {e.get('turns', 0):.1f} giri, {e.get('dur', 0):.1f} s"
    if k == "p":
        return f"pausa {e.get('dur', 0):.0f} s"
    return "caduta"


def write_note(folder: Path, log: Path, videos: list[str], wait: bool, align: str, res: dict, name: str) -> None:
    live, full = res["live"], res["full"]
    start_s = (live["start"] or 0) / RATE
    end_s = live["end"] / RATE
    log_s = live["samples"] / RATE
    c = full["counts"]
    lines = [
        f"Log: {log.relative_to(REPO)}  ({log_s:.1f} s)",
        "Video del pattinaggio: " + ", ".join(Path(v).name for v in videos),
        f"Allineamento: {align}",
        "",
        "Video della web app: secondo 0 = secondo 0 del log (app_phone.mp4 layout telefono, app_desktop.mp4 layout computer; tutti e due mostrano la pagina intera).",
        ("Start premuto prima del log: l'allenamento parte sui tre colpi a "
         f"{start_s:.2f} s del log (prima la pagina aspetta i colpi)." if wait else
         "L'allenamento parte al secondo 0 del log."),
        f"Fine allenamento: {end_s:.2f} s del log, " + ("sui tre colpi di fine." if live["ended_by"] == "taps"
                                                        else "fine del log."),
        f"Risultati sullo schermo da {end_s:.1f} s per {HOLD_S:.0f} s.",
        "",
        f"Report: {full['dur_s']:.0f} s di allenamento, {c['jumps']} salti, {c['spins']} trottole, "
        f"{c['falls']} cadute, {c['pauses']} pause, {full['strides']} spinte.",
        "",
        "Eventi. 'Fatto' = quando succede, 'In app' = quando compare nell'app (il motore lo conferma dopo).",
        "Tempi in secondi del log (= secondi del video dell'app); tra parentesi il cronometro dell'app.",
    ]
    clip = OFFSETS.get(name)
    if clip:
        lines.append(f"'Video' = minuto in {clip[0]} (tempo log {'-' if clip[1] >= 0 else '+'} {abs(clip[1]):g} s); un minuto negativo è in una clip "
                     "precedente.")
    for at, e in live["events"]:
        done = start_s + e.get("t", 0)
        where = ""
        if clip:
            v = done - clip[1]
            where = f"   video {'-' if v < 0 else ''}{mmss(abs(v))}"
        lines.append(f"  fatto {done:7.2f} s ({mmss(e.get('t', 0))})   in app {at / RATE:7.2f} s{where}   {describe(e)}")
    if not live["events"]:
        lines.append("  nessun evento")
    (folder / "note.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")


def prepare() -> None:
    build_tool()
    for sid, (name, rel, videos, wait, align) in enumerate(SESSIONS, start=1):
        log = LOGS / rel
        folder = OUT / name
        folder.mkdir(parents=True, exist_ok=True)
        res = run_engine(samples_500(log), wait, sid)
        (folder / "report.json").write_text(json.dumps(res["full"], indent=2) + "\n", encoding="utf-8")
        (folder / "live.json").write_text(json.dumps(res["live"]) + "\n", encoding="utf-8")
        write_note(folder, log, videos, wait, align, res, name)
        c = res["full"]["counts"]
        print(f"{name:45s} {res['full']['dur_s']:6.1f} s  salti {c['jumps']:2d}  trottole {c['spins']:2d}  "
              f"cadute {c['falls']}  pause {c['pauses']}  spinte {res['full']['strides']}")


# ------------------------------------------------------------------ live replay server
class Replay:
    """The board's answers at the current replay time, from live.json."""

    def __init__(self, live: dict, full: dict, raw: bytes, sid: int):
        self.live, self.full, self.raw, self.sid = live, full, raw, sid
        self.t0: float | None = None

    def sample(self) -> int:
        if self.t0 is None:
            return 0
        return int((time.monotonic() - self.t0) * RATE)

    def status(self) -> str:
        s = self.sample()
        start = self.live["start"]
        waiting = self.t0 is None or start is None or s < start
        done = s >= self.live["end"]
        state = "results" if done else "training"
        fed = 0 if waiting else min(s, self.live["end"]) - start
        tap_end = int(done and self.live["ended_by"] == "taps")
        return (f"state={state}\nm4=1\nm7=1\nsensor=1\nusb=0\nlive=1\nflash=1\nwhoami=25\noverflow=0\n"
                f"fed={fed}\nerror=\nraw=0\nraw_bytes=0\nraw_note=\nsid={self.sid}\n"
                f"waiting={int(waiting and not done)}\ntap_end={tap_end}\n")

    def summary(self) -> dict:
        s = self.sample()
        snaps = self.live["snaps"]
        best = snaps[0][1] if snaps else {"sid": self.sid, "closed": False, "dur_s": 0, "events": 0}
        for at, js in snaps:
            if at > s:
                break
            best = js
        return best

    def events(self, start: int) -> dict:
        s = self.sample()
        shown = [e for at, e in self.live["events"] if at <= s]
        return {"sid": self.sid, "from": start, "total": len(shown), "ev": shown[start:start + 25]}

    def preview(self) -> str:
        i = min(self.sample(), len(self.raw) // 12 - 1)
        ax, ay, az, gx, gy, gz = struct.unpack_from("<6h", self.raw, i * 12)
        return (f"ax={ax / 2048:.3f}\nay={ay / 2048:.3f}\naz={az / 2048:.3f}\n"
                f"gx={gx / 16.384:.2f}\ngy={gy / 16.384:.2f}\ngz={gz / 16.384:.2f}\n")


def make_handler(replay: Replay):
    types = {".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8",
             ".js": "text/javascript; charset=utf-8", ".json": "application/json", ".svg": "image/svg+xml"}

    class Handler(BaseHTTPRequestHandler):
        def log_message(self, *args):
            pass

        def send(self, code: int, body: bytes, kind: str) -> None:
            try:
                self.send_response(code)
                self.send_header("Content-Type", kind)
                self.send_header("Content-Length", str(len(body)))
                self.send_header("Cache-Control", "no-store")
                self.end_headers()
                self.wfile.write(body)
            except ConnectionError:
                pass

        def do_GET(self):
            path = self.path.split("?")[0]
            if path == "/status":
                return self.send(200, replay.status().encode(), "text/plain")
            if path == "/report":
                return self.send(200, json.dumps(replay.summary()).encode(), "application/json")
            if path == "/events":
                start = int(self.path.split("from=")[1].split("&")[0]) if "from=" in self.path else 0
                return self.send(200, json.dumps(replay.events(start)).encode(), "application/json")
            if path == "/report.json":
                return self.send(200, json.dumps(replay.full).encode(), "application/json")
            if path == "/preview":
                return self.send(200, replay.preview().encode(), "text/plain")
            name = "index.html" if path == "/" else path.lstrip("/")
            file = (WEB / name).resolve()
            if WEB not in file.parents or not file.is_file():
                return self.send(404, b"not found", "text/plain")
            self.send(200, file.read_bytes(), types.get(file.suffix, "application/octet-stream"))

        def do_POST(self):
            self.send(200, b"ok", "text/plain")

    return Handler


LAYOUTS = {
    # name: CSS viewport, device scale (video = viewport x scale). The height is
    # only the minimum: the screen is made as tall as the whole page, so every
    # card is in the video and nothing has to scroll.
    "phone": ({"width": 390, "height": 844}, 2),        # 780 wide
    "desktop": ({"width": 1280, "height": 720}, 1.5),   # 1920 wide
}


def page_height(url: str, replay: "Replay", width: int, minimum: int) -> int:
    """The tallest the page gets during the replay: waiting, a few moments of
    the training and the results, in CSS pixels, rounded up to 4."""
    from playwright.sync_api import sync_playwright
    live = replay.live
    start = (live["start"] or 0) / RATE
    end = live["end"] / RATE
    moments = [None] + [start + f * (end - start) for f in (0.25, 0.5, 0.75, 0.98)] + [end + 3]
    tallest = minimum
    with sync_playwright() as p:
        browser = p.chromium.launch(channel="chrome")
        page = browser.new_page(viewport={"width": width, "height": minimum}, color_scheme="dark")
        for at in moments:
            replay.t0 = None if at is None else time.monotonic() - at
            page.goto(url, wait_until="networkidle")
            page.wait_for_timeout(3500)
            tallest = max(tallest, page.evaluate("document.documentElement.scrollHeight"))
        browser.close()
    replay.t0 = None
    return -(-tallest // 4) * 4


def beep_wav(path: Path) -> None:
    """The page's beep: two 880 Hz blips, 0.22 s apart, 0.16 s each."""
    import math
    import wave
    rate = 44100
    out = bytearray()
    for i in range(int(0.40 * rate)):
        t = i / rate
        v = 0.0
        for at in (0.0, 0.22):
            u = t - at
            if 0 <= u < 0.16:
                env = 0.4 * min(1.0, u / 0.02) * math.exp(-max(0.0, u - 0.02) * 30)
                v += env * math.sin(2 * math.pi * 880 * u)
        out += struct.pack("<h", int(max(-1, min(1, v)) * 32767))
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(bytes(out))


def add_voice(video: Path, dest: Path, said: list[tuple[str, float]], length: float) -> None:
    """Muxes the page's announcements into the video: the beep at once, the
    voice 0.45 s later, as announce() does. A silent track when there is none."""
    work = video.parent / f".{video.stem}_audio"
    work.mkdir(exist_ok=True)
    inputs, chains, labels = ["-i", str(video)], [], []
    n = 1
    if said:
        beep = work / "beep.wav"
        beep_wav(beep)
    for i, (text, t) in enumerate(said):
        speech = work / f"say{i}.aiff"
        subprocess.run(["say", "-v", "Samantha", "-o", str(speech), text], check=True)
        for f, at in ((beep, t), (speech, t + 0.45)):
            inputs += ["-i", str(f)]
            ms = max(0, int(at * 1000))
            chains.append(f"[{n}:a]aresample=44100,aformat=channel_layouts=mono,adelay={ms}:all=1[a{n}]")
            labels.append(f"[a{n}]")
            n += 1
    inputs += ["-f", "lavfi", "-t", f"{length:.3f}", "-i", "anullsrc=r=44100:cl=mono"]
    labels.append(f"[{n}:a]")
    graph = ";".join(chains + [f"{''.join(labels)}amix=inputs={len(labels)}:normalize=0:duration=longest,"
                               f"atrim=0:{length:.3f}[aout]"])
    subprocess.run(["ffmpeg", "-v", "error", "-y", *inputs, "-filter_complex", graph, "-map", "0:v", "-map", "[aout]",
                    "-c:v", "copy", "-c:a", "aac", "-b:a", "96k", "-movflags", "+faststart", str(dest)], check=True)
    video.unlink()
    shutil.rmtree(work, ignore_errors=True)


def step(what: str) -> None:
    if __import__("os").environ.get("DEBUG"):
        print(f"  [{time.strftime('%H:%M:%S')}] {what}", file=sys.stderr, flush=True)


def record(job: tuple[int, str]) -> str:
    """Records the page while the replay runs in real time. Chrome sends a frame
    each time the page repaints, with its time; a thread hands ffmpeg, 30 times
    a second, the frame that was on screen at that moment. Second 0 of the video
    is second 0 of the replay."""
    import base64
    import collections

    sid, layout = job
    name, rel, videos, wait, align = SESSIONS[sid - 1]
    from playwright.sync_api import sync_playwright

    folder = OUT / name
    live = json.loads((folder / "live.json").read_text())
    full = json.loads((folder / "report.json").read_text())
    raw = samples_500(LOGS / rel)
    replay = Replay(live, full, raw, sid)
    server = ThreadingHTTPServer(("127.0.0.1", 0), make_handler(replay))
    threading.Thread(target=server.serve_forever, daemon=True).start()
    url = f"http://127.0.0.1:{server.server_address[1]}/"
    base, scale = LAYOUTS[layout]
    step("measure")
    viewport = {"width": base["width"], "height": page_height(url, replay, base["width"], base["height"])}
    step(f"viewport {viewport}")
    size = (round(viewport["width"] * scale), round(viewport["height"] * scale))
    length = live["samples"] / RATE + HOLD_S
    fps = 30
    total = int(length * fps)
    dest = folder / f"app_{layout}.mp4"
    part = folder / f".app_{layout}.partial.mp4"  # renamed to dest only once complete
    frames: collections.deque = collections.deque()  # (wall time, jpeg bytes)
    lock = threading.Lock()
    state = {"t0": None, "written": 0, "dup": 0}
    ffmpeg = subprocess.Popen(
        ["ffmpeg", "-v", "error", "-y", "-f", "image2pipe", "-framerate", str(fps), "-c:v", "mjpeg", "-i", "-",
         "-vf", f"scale={size[0]}:{size[1]}:flags=lanczos:in_range=full:out_range=tv,format=yuv420p",
         "-c:v", "libx264", "-threads", "8", "-preset", "veryfast", "-crf", "26", "-tune", "animation", "-profile:v", "high", "-color_range", "tv",
         "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709",
         "-movflags", "+faststart", str(part)], stdin=subprocess.PIPE)

    def writer():
        while state["t0"] is None:
            time.sleep(0.01)
        t0 = state["t0"]
        last = None
        for k in range(total):
            target = t0 + k / fps
            while time.time() < target + 0.4:  # frames reach us a little late
                time.sleep(0.005)
            with lock:
                while frames and frames[0][0] <= target:
                    last = frames.popleft()[1]
            if last is None:
                with lock:
                    last = frames[0][1] if frames else None
                if last is None:
                    continue
            ffmpeg.stdin.write(last)
            state["written"] += 1
            if k % 150 == 0:
                step(f"k={k} deque={len(frames)} ts0={frames[0][0] if frames else None} target={target:.2f}")
        ffmpeg.stdin.close()

    with sync_playwright() as p:
        # The screencast captures Chrome's own window: it must be the size of the
        # screen emulated, at its pixel density, or the frames come small and cut.
        step("launch")
        browser = p.chromium.launch(channel="chrome", args=[
            f"--force-device-scale-factor={scale}", f"--window-size={viewport['width']},{viewport['height']}"])
        ctx = browser.new_context(viewport=viewport, device_scale_factor=scale, color_scheme="dark")
        page = ctx.new_page()
        step("goto")
        page.goto(url, wait_until="networkidle")
        step("splash")
        page.wait_for_function("!document.getElementById('splash') && !document.body.classList.contains('booting')",
                               timeout=30000)
        announced: list[tuple[str, float]] = []  # (text, wall time)
        page.expose_function("__announced", lambda text, ms: announced.append((text, ms / 1000)))
        page.evaluate("""() => { window.announce = (text) => window.__announced(text, Date.now()); }""")
        step("screencast")
        cdp = ctx.new_cdp_session(page)
        acks: collections.deque = collections.deque()

        def on_frame(ev):
            data = base64.b64decode(ev["data"])
            if "frame" not in state:
                state["frame"] = (ev["metadata"]["deviceWidth"], ev["metadata"]["deviceHeight"],
                                  ev["metadata"]["pageScaleFactor"])
                state["first"] = data
            with lock:
                frames.append((ev["metadata"]["timestamp"], data))
            acks.append(ev["sessionId"])

        # Frames are acked from here, not from the handler: a blocking call made
        # inside the handler keeps its stack, frame data included, in memory for
        # good (28 MB/s on the phone layout).
        def pump(ms):
            end = time.monotonic() + ms / 1000
            while True:
                while acks:
                    cdp.send("Page.screencastFrameAck", {"sessionId": acks.popleft()})
                if time.monotonic() >= end:
                    return
                page.wait_for_timeout(5)

        cdp.on("Page.screencastFrame", on_frame)
        cdp.send("Page.startScreencast", {"format": "jpeg", "quality": 92, "maxWidth": size[0],
                                          "maxHeight": size[1], "everyNthFrame": 1})
        pump(1500)  # the first live numbers have settled
        step(f"recording, first frame {'yes' if 'first' in state else 'NO'}")
        thread = threading.Thread(target=writer, daemon=True)
        thread.start()
        replay.t0 = time.monotonic()
        state["t0"] = time.time()
        while thread.is_alive():
            pump(200)
        # The video is complete once ffmpeg exits: finish it before closing
        # Chrome, whose shutdown can hang while frames are still acked.
        if ffmpeg.wait() != 0:
            raise RuntimeError(f"{name} {layout}: ffmpeg failed")
        add_voice(part, dest, [(text, t - state["t0"]) for text, t in announced], length)
        step(f"video written, voice at {[(x, round(t - state['t0'], 2)) for x, t in announced]}")
        cdp.remove_listener("Page.screencastFrame", on_frame)
        threading.Timer(20, lambda: __import__("os")._exit(0)).start()  # a stuck shutdown ends the process
        try:
            cdp.send("Page.stopScreencast")
        except Exception:  # noqa: BLE001
            pass
        browser.close()
    server.shutdown()
    from PIL import Image
    import io
    w, h = Image.open(io.BytesIO(state["first"])).size
    voice = ", ".join(f"'{x}' a {t - state['t0']:.1f} s" for x, t in announced) or "nessuna voce"
    return f"{name} {layout}: {length:.0f} s, {state['written']} fotogrammi, catturati a {w}x{h}, {voice}"


def main() -> None:
    import os
    cmd = sys.argv[1] if len(sys.argv) > 1 else "prepare"
    if cmd == "prepare":
        prepare()
    elif cmd == "one":  # one video: one <sid> <layout>
        print(record((int(sys.argv[2]), sys.argv[3])), flush=True)
        os._exit(0)
    elif cmd == "record":
        wanted = sys.argv[2:]
        jobs = [(sid, layout) for sid, s in enumerate(SESSIONS, start=1)
                if not wanted or any(w in s[0] for w in wanted) for layout in LAYOUTS
                if "FORCE" in os.environ or not (OUT / s[0] / f"app_{layout}.mp4").exists()]
        # longest first, so the long session does not finish last alone
        jobs.sort(key=lambda j: -json.loads((OUT / SESSIONS[j[0] - 1][0] / "live.json").read_text())["samples"])
        workers = int(os.environ.get("WORKERS", "3"))
        running: list[subprocess.Popen] = []
        failed = 0
        while jobs or running:
            while jobs and len(running) < workers:
                sid, layout = jobs.pop(0)
                running.append(subprocess.Popen([sys.executable, __file__, "one", str(sid), layout]))
                time.sleep(3)  # Chromes launched together sometimes stall
            time.sleep(1)
            for proc in [r for r in running if r.poll() is not None]:
                running.remove(proc)
                failed += proc.returncode != 0
        print("finito" + (f", {failed} video falliti" if failed else ""), flush=True)
    else:
        raise SystemExit(__doc__)


if __name__ == "__main__":
    main()
