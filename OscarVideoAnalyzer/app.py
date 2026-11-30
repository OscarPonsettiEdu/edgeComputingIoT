"""Oscar Video Analyzer: from a skating video to a reviewed session recap.

Start it with run.command (double click) or `.venv/bin/python app.py`. Everything
else happens in the browser page it opens: choose the video, click the skater,
wait for the analysis, review the points, export.

The work for a video goes in videos/<video name>.oscar/, next to this file:
skater.json, pose.npz, events.json, review.json, the exports, and realtime.mp4
for a slow-motion video. The videos themselves stay where they are.
"""
import hashlib
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import threading
import time
import traceback
import webbrowser
from datetime import datetime
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from urllib.parse import parse_qs, urlparse

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
WEB = os.path.join(HERE, "web")
HOME = os.path.join(os.path.expanduser("~"), ".oscar_video_analyzer")
VIDEOS = os.path.join(HERE, "videos")
RECENT = os.path.join(HOME, "recent.json")
ANALYSIS_FPS = 30.0

JUMPS = ["Loop", "Toe loop", "Waltz", "Salchow"]
SPINS = ["Upright spin", "Sit spin"]
OTHER = ["Fall", "Pause", "Toe taps", "Strides", "Other"]
G = 9.81

lock = threading.RLock()
# source: the file the user opened; video: the file played and analysed (the real-time copy of a slow-motion video)
CUR = {"source": None, "video": None, "work": None, "info": None}
JOB = {"stage": "idle", "progress": 0.0, "eta": 0.0, "msg": "", "error": "", "video": None, "cancel": False}
PICK = {}


# ------------------------------------------------------------------ helpers
def load_json(path, default):
    try:
        with open(path) as f:
            return json.load(f)
    except (OSError, ValueError):
        return default


def save_json(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".tmp"
    with open(tmp, "w") as f:
        json.dump(data, f, indent=1)
    os.replace(tmp, path)


def workdir(video):
    """videos/<stem>.oscar/. Two videos with the same name from different folders get
    <stem>-<hash>.oscar for the second. A work folder an older version left next to the
    video is moved here, so its analysis and review are kept."""
    stem = os.path.splitext(os.path.basename(video))[0]
    d = os.path.join(VIDEOS, stem + ".oscar")
    owner = load_json(os.path.join(d, "source.json"), {}).get("video")
    if owner and owner != video:
        d = os.path.join(VIDEOS, f"{stem}-{hashlib.md5(video.encode()).hexdigest()[:8]}.oscar")
    old = os.path.join(os.path.dirname(video), stem + ".oscar")
    if not os.path.exists(d) and os.path.isdir(old) and os.path.dirname(old) != VIDEOS:
        os.makedirs(VIDEOS, exist_ok=True)
        shutil.move(old, d)
    os.makedirs(d, exist_ok=True)
    save_json(os.path.join(d, "source.json"), {"video": video})
    return d


def video_info(video):
    info = {"name": os.path.basename(video), "fps": 0.0, "duration": 0.0, "width": 0, "height": 0}
    if shutil.which("ffprobe"):
        try:
            out = subprocess.run(
                ["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                 "stream=avg_frame_rate,nb_frames,duration,width,height:format=duration",
                 "-of", "json", video], capture_output=True, text=True, timeout=30).stdout
            j = json.loads(out)
            s = j["streams"][0]
            dur = float(s.get("duration") or j.get("format", {}).get("duration") or 0)
            n = int(s.get("nb_frames") or 0)
            a, b = s.get("avg_frame_rate", "0/1").split("/")
            info.update(duration=dur, width=int(s["width"]), height=int(s["height"]),
                        fps=(n / dur) if n and dur else (float(a) / float(b) if float(b) else 0))
        except Exception:
            pass
    if not info["fps"]:
        import cv2
        cap = cv2.VideoCapture(video)
        fps = cap.get(cv2.CAP_PROP_FPS) or 30
        n = cap.get(cv2.CAP_PROP_FRAME_COUNT) or 0
        info.update(fps=fps, duration=n / fps, width=int(cap.get(cv2.CAP_PROP_FRAME_WIDTH)),
                    height=int(cap.get(cv2.CAP_PROP_FRAME_HEIGHT)))
        cap.release()
    return info


def slow_factor(video):
    """How many times a phone slow-motion video is slowed down in the file (1 if not), and its capture rate.

    Android writes the capture rate in com.android.capture.fps: a Samsung Slow motion video
    is captured at 240 fps and stored at 30, every frame kept, the audio slowed as much."""
    if not shutil.which("ffprobe"):
        return 1.0
    try:
        out = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                              "stream=r_frame_rate:format_tags", "-of", "json", video],
                             capture_output=True, text=True, timeout=30).stdout
        j = json.loads(out)
        cap = float(j.get("format", {}).get("tags", {}).get("com.android.capture.fps", 0))
        a, b = j["streams"][0]["r_frame_rate"].split("/")
        k = cap / (float(a) / float(b))
    except Exception:
        return 1.0, 0.0
    return (round(k, 3), cap) if k >= 1.5 else (1.0, 0.0)


def real_time_copy(video, work, k):
    """The slow-motion video at its real speed, next to the work: the video stream is copied
    with its timestamps divided by k, nothing re-encoded, and the audio is sped up by k."""
    out = os.path.join(work, "realtime.mp4")
    if os.path.exists(out) and os.path.getmtime(out) >= os.path.getmtime(video):
        return out
    if not shutil.which("ffmpeg"):
        raise RuntimeError("This is a slow-motion video: ffmpeg is needed to bring it to real time "
                           "(brew install ffmpeg).")
    sr = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries",
                         "stream=sample_rate", "-of", "csv=p=0", video],
                        capture_output=True, text=True, timeout=30).stdout.strip()
    tmp = out[:-4] + ".part.mp4"
    cmd = ["ffmpeg", "-v", "error", "-y", "-itsscale", repr(1.0 / k), "-i", video, "-map", "0:v:0", "-c:v", "copy"]
    if sr:
        cmd += ["-map", "0:a:0", "-af", f"asetrate={int(float(sr) * k)},aresample=48000", "-c:a", "aac", "-b:a", "160k"]
    codec = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries",
                            "stream=codec_name", "-of", "csv=p=0", video],
                           capture_output=True, text=True, timeout=30).stdout.strip()
    if codec == "hevc":
        cmd += ["-tag:v", "hvc1"]          # so Safari and Chrome on the Mac play it
    cmd += ["-movflags", "+faststart", tmp]
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        raise RuntimeError("Could not bring the slow-motion video to real time: " + r.stderr.strip()[-300:])
    os.replace(tmp, out)
    return out


def remember(video, work):
    items = [r for r in load_json(RECENT, []) if r.get("video") != video]
    rev = load_json(os.path.join(work, "review.json"), {}).get("items", [])
    done = sum(1 for it in rev if it.get("status"))
    items.insert(0, {"video": video, "work": work, "updated": time.time(),
                     "points": len(rev), "reviewed": done,
                     "analysed": os.path.exists(os.path.join(work, "events.json"))})
    save_json(RECENT, items[:20])


def mmss(t):
    if t is None:
        return "—"
    return f"{int(t // 60)}:{t % 60:06.3f}"


def kind_of(element):
    if element in JUMPS:
        return "jump"
    if element in SPINS:
        return "spin"
    return "other"


# ------------------------------------------------------------------ review state
def review_state():
    work = CUR["work"]
    ev = load_json(os.path.join(work, "events.json"), {"events": []})["events"]
    old = load_json(os.path.join(work, "review.json"), {}).get("items", [])
    byid = {it["id"]: it for it in old}
    items = [it for it in old if it.get("added")]
    for e in ev:
        it = {"id": e["id"], "t": e["t"], "t0": e["t0"], "t1": e["t1"], "kind": e["kind"],
              "guess": e["guess"], "info": e.get("info", ""), "status": None, "element": "",
              "note": "", "start": None, "end": None, "revs": None, "added": False,
              "suggest": e.get("suggest", ""), "said": e.get("said", "")}
        if e["id"] in byid:
            for k in ("status", "element", "note", "start", "end", "revs"):
                it[k] = byid[e["id"]].get(k, it[k])
        items.append(it)
    items.sort(key=lambda x: x["t"])
    evj = load_json(os.path.join(work, "events.json"), {})
    return {"items": items, **CUR["info"], "skater_in_frame": evj.get("skater_in_frame"),
            "voice": evj.get("voice", [])}


def analysis(items):
    """The kept points, in time order, with the measures derived from the marks."""
    fps = CUR["info"]["fps"]
    out = []
    for it in items:
        if it.get("status") != "yes":
            continue
        el = it.get("element") or ""
        kind = kind_of(el) if el else it["kind"]
        name = el or {"jump": "Jump (type not set)", "spin": "Spin (type not set)"}.get(it["kind"], "Point")
        if el == "Other" and it.get("guess", "").rstrip("?") in ("Flip", "Lutz", "Axel"):
            name = it["guess"].rstrip("?")
            kind = "jump"
        s, e = it.get("start"), it.get("end")
        row = {"time": s if s is not None else it["t"], "element": name, "kind": kind,
               "start": s, "end": e,
               "start_frame": round(s * fps) if s is not None else None,
               "end_frame": round(e * fps) if e is not None else None,
               "note": (it.get("note") or "").strip()}
        if s is not None and e is not None and e > s:
            row["duration_s"] = round(e - s, 3)
            if kind == "jump":
                row["flight_s"] = round(e - s, 3)
                row["height_cm"] = round(100 * G * (e - s) ** 2 / 8, 1)
        if kind == "spin":
            row["revolutions"] = it.get("revs")
            if it["kind"] == "spin" and not it.get("added"):
                row["detected"] = it.get("info")
        out.append(row)
    out.sort(key=lambda r: r["time"])
    return out


def export_text(items):
    info = CUR["info"]
    rows = analysis(items)
    n = lambda names: {x: sum(1 for r in rows if r["element"] == x) for x in names}
    jumps = [r for r in rows if r["kind"] == "jump"]
    spins = [r for r in rows if r["kind"] == "spin"]
    jn, sn, on = n(JUMPS), n(SPINS), n(OTHER)
    seen = sum(1 for it in items if it.get("status"))
    kept = sum(1 for it in items if it.get("status") == "yes")
    lines = [
        "OSCAR VIDEO ANALYZER",
        f"Video: {info['name']} ({info['fps']:.2f} fps, {mmss(info['duration'])[:-4]})"
        + (f", slow motion x{info['slow']:g} brought to real time" if info.get("slow", 1) > 1 else ""),
        f"Exported: {datetime.now():%Y-%m-%d %H:%M}",
        "",
        "SUMMARY",
        f"Jumps: {len(jumps)} (" + ", ".join(f"{k} {v}" for k, v in jn.items()) + ")",
        f"Spins: {len(spins)} (" + ", ".join(f"{k} {v}" for k, v in sn.items()) + ")",
        "Other: " + ", ".join(f"{k} {v}" for k, v in on.items()),
        f"Reviewed: {seen} of {len(items)} points ({kept} kept, {seen - kept} rejected)",
    ]
    fl = [r["flight_s"] for r in jumps if "flight_s" in r]
    if fl:
        lines.append(f"Flight: {len(fl)} jumps marked, mean {sum(fl) / len(fl):.3f} s, "
                     f"min {min(fl):.3f} s, max {max(fl):.3f} s")
    lines += ["", "TIMELINE"]
    for r in rows:
        parts = [f"{mmss(r['time'])}  {r['element']:<20}"]
        if r["kind"] == "jump" and "flight_s" in r:
            parts.append(f"takeoff {mmss(r['start'])} (frame {r['start_frame']}), "
                         f"landing {mmss(r['end'])} (frame {r['end_frame']}), "
                         f"flight {r['flight_s']:.3f} s, height {r['height_cm']:.1f} cm")
        elif "duration_s" in r:
            parts.append(f"from {mmss(r['start'])} to {mmss(r['end'])}, {r['duration_s']:.2f} s")
        if r.get("revolutions"):
            parts.append(f"{r['revolutions']} revolutions")
        if r["note"]:
            parts.append(r["note"].replace("\n", " "))
        lines.append(" · ".join(parts))
    return "\n".join(lines) + "\n"


def export_json(items):
    info = CUR["info"]
    return {"tool": "Oscar Video Analyzer", "video": info["name"], "fps": info["fps"],
            "duration_s": info["duration"], "exported": datetime.now().isoformat(timespec="seconds"),
            "elements": analysis(items)}


# ------------------------------------------------------------------ analysis job
def job_run(video, work, sig):
    from analyzer import detect, pose, voice
    try:
        npz = os.path.join(work, "pose.npz")
        if not os.path.exists(npz):
            with lock:
                JOB.update(stage="pose", progress=0.0, eta=0.0, msg="Loading the pose model…")

            def prog(p, eta, t):
                with lock:
                    JOB.update(progress=p, eta=eta, msg=f"Finding the skater's body: {mmss(t)[:-4]} of video")

            ok = pose.run(video, npz, ANALYSIS_FPS, prog, lambda: JOB["cancel"])
            if not ok:
                with lock:
                    JOB.update(stage="cancelled", msg="Analysis cancelled")
                return
        said = load_json(os.path.join(work, "voice.json"), None)
        if said is None:
            said = []
            if voice.available():
                with lock:
                    JOB.update(stage="voice", progress=0.0, eta=0.0,
                               msg="Listening for the element names said near the phone…")

                def vprog(p):
                    with lock:
                        JOB.update(progress=p)
                try:
                    said = voice.listen(video, vprog)
                    save_json(os.path.join(work, "voice.json"), said)
                except Exception:
                    traceback.print_exc()
        with lock:
            JOB.update(stage="detect", progress=1.0, eta=0.0, msg="Finding jumps, spins and pauses…")
        ev = detect.detect(npz, sig)
        ev["events"] += voice.link(ev["events"], said)
        ev["events"].sort(key=lambda e: e["t"])
        for k, e in enumerate(ev["events"]):
            e["id"] = k + 1
        ev["voice"] = said
        save_json(os.path.join(work, "events.json"), ev)
        remember(video, work)
        with lock:
            JOB.update(stage="ready", msg=f"{len(ev['events'])} points found")
    except Exception as exc:
        traceback.print_exc()
        with lock:
            JOB.update(stage="error", error=str(exc), msg="The analysis failed")


def start_job(sig):
    with lock:
        if JOB["stage"] in ("pose", "voice", "detect"):
            return False
        JOB.update(stage="pose", progress=0.0, eta=0.0, msg="Starting…", error="", video=CUR["source"], cancel=False)
    threading.Thread(target=job_run, args=(CUR["video"], CUR["work"], sig), daemon=True).start()
    return True


# ------------------------------------------------------------------ http
class Handler(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def send(self, code, body, ctype="application/json", extra=None):
        if isinstance(body, (dict, list)):
            body = json.dumps(body).encode()
        elif isinstance(body, str):
            body = body.encode()
        self.send_response(code)
        self.send_header("Content-Type", ctype)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        for k, v in (extra or {}).items():
            self.send_header(k, v)
        self.end_headers()
        self.wfile.write(body)

    def body(self):
        n = int(self.headers.get("Content-Length") or 0)
        return json.loads(self.rfile.read(n) or b"{}")

    # ---------------------------------------------------------------- GET
    def do_GET(self):
        u = urlparse(self.path)
        p, q = u.path, parse_qs(u.query)
        static = {"/": ("index.html", "text/html; charset=utf-8"),
                  "/app.js": ("app.js", "text/javascript; charset=utf-8"),
                  "/style.css": ("style.css", "text/css; charset=utf-8"),
                  "/logo.svg": ("logo.svg", "image/svg+xml")}
        if p in static:
            name, ctype = static[p]
            with open(os.path.join(WEB, name), "rb") as f:
                return self.send(200, f.read(), ctype)
        if p == "/api/home":
            recent = [r for r in load_json(RECENT, []) if os.path.exists(r.get("video", ""))]
            with lock:
                return self.send(200, {"recent": recent, "job": dict(JOB), "video": CUR["source"]})
        if p == "/api/status":
            with lock:
                return self.send(200, dict(JOB))
        if p == "/api/info":
            return self.send(200, CUR["info"] or {})
        if p == "/api/state":
            if not CUR["work"]:
                return self.send(409, {"error": "no video open"})
            return self.send(200, review_state())
        if p == "/api/export":
            if not CUR["work"]:
                return self.send(409, {"error": "no video open"})
            items = review_state()["items"]
            stem = os.path.splitext(CUR["info"]["name"])[0]
            fmt = q.get("fmt", ["txt"])[0]
            if fmt == "json":
                data, name, ctype = json.dumps(export_json(items), indent=1), f"{stem}-analysis.json", "application/json"
            else:
                data, name, ctype = export_text(items), f"{stem}-analysis.txt", "text/plain; charset=utf-8"
            with open(os.path.join(CUR["work"], name), "w") as f:
                f.write(data)
            return self.send(200, data, ctype, {"Content-Disposition": f'attachment; filename="{name}"'})
        if p == "/video":
            return self.video()
        return self.send(404, {"error": "not found"})

    def video(self):
        path = CUR["video"]
        if not path:
            return self.send(404, {"error": "no video"})
        size = os.path.getsize(path)
        rng = self.headers.get("Range")
        start, end = 0, size - 1
        if rng:
            m = re.match(r"bytes=(\d*)-(\d*)", rng)
            if m and m.group(1):
                start = int(m.group(1))
                if m.group(2):
                    end = min(int(m.group(2)), size - 1)
            elif m and m.group(2):
                start = max(0, size - int(m.group(2)))
        length = end - start + 1
        self.send_response(206 if rng else 200)
        self.send_header("Content-Type", "video/mp4")
        self.send_header("Accept-Ranges", "bytes")
        self.send_header("Content-Length", str(length))
        if rng:
            self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
        self.end_headers()
        try:
            with open(path, "rb") as f:
                f.seek(start)
                left = length
                while left > 0:
                    chunk = f.read(min(1 << 20, left))
                    if not chunk:
                        break
                    self.wfile.write(chunk)
                    left -= len(chunk)
        except (BrokenPipeError, ConnectionResetError):
            pass

    # ---------------------------------------------------------------- POST
    def do_POST(self):
        p = urlparse(self.path).path
        try:
            data = self.body()
        except ValueError:
            return self.send(400, {"error": "bad json"})
        if p == "/api/choose":
            return self.choose()
        if p == "/api/open":
            return self.open_video(data.get("path", ""))
        if p == "/api/pick":
            return self.pick(data)
        if p == "/api/analyze":
            if not CUR["video"]:
                return self.send(409, {"error": "no video open"})
            sig = PICK.get(CUR["video"], {}).get("sig")
            if data.get("reanalyze"):
                for name in ("events.json",):
                    fp = os.path.join(CUR["work"], name)
                    if os.path.exists(fp):
                        os.remove(fp)
            ok = start_job(sig)
            return self.send(200 if ok else 409, {"started": ok})
        if p == "/api/cancel":
            with lock:
                JOB["cancel"] = True
            return self.send(200, {"ok": True})
        if p == "/api/save":
            if not CUR["work"]:
                return self.send(409, {"error": "no video open"})
            with lock:
                save_json(os.path.join(CUR["work"], "review.json"), {"items": data.get("items", [])})
                remember(CUR["source"], CUR["work"])
            return self.send(200, {"ok": True})
        if p == "/api/close":
            with lock:
                CUR.update(source=None, video=None, work=None, info=None)
            return self.send(200, {"ok": True})
        return self.send(404, {"error": "not found"})

    def choose(self):
        script = ('POSIX path of (choose file with prompt "Choose a skating video" '
                  'of type {"public.movie"})')
        try:
            r = subprocess.run(["osascript", "-e", script], capture_output=True, text=True, timeout=600)
        except (OSError, subprocess.TimeoutExpired) as exc:
            return self.send(200, {"error": str(exc)})
        if r.returncode != 0:
            return self.send(200, {"cancelled": True})
        return self.send(200, {"path": r.stdout.strip()})

    def open_video(self, path):
        path = os.path.abspath(os.path.expanduser(path.strip().strip('"').strip("'")))
        if not os.path.isfile(path):
            return self.send(200, {"error": f"File not found: {path}"})
        info = video_info(path)
        if not info["duration"]:
            return self.send(200, {"error": "This file does not look like a video."})
        work = workdir(path)
        play, (k, cap) = path, slow_factor(path)
        if k > 1:
            try:
                play = real_time_copy(path, work, k)
            except RuntimeError as exc:
                return self.send(200, {"error": str(exc)})
            # the capture rate, not frames / duration: the first frame starts a little late
            info = dict(video_info(play), name=info["name"], slow=k, fps=cap)
        with lock:
            CUR.update(source=path, video=play, work=work, info=info)
            sk = load_json(os.path.join(work, "skater.json"), None)
            if sk:
                PICK[play] = sk
            running = JOB["stage"] in ("pose", "voice", "detect") and JOB["video"] == path
        if os.path.exists(os.path.join(work, "events.json")):
            stage = "review"
        elif running:
            stage = "analyzing"
        else:
            stage = "pick"
        remember(path, work)
        return self.send(200, {"stage": stage, "info": info, "work": work,
                               "skater": PICK.get(play)})

    def pick(self, data):
        from analyzer import pose
        if not CUR["video"]:
            return self.send(409, {"error": "no video open"})
        t, x, y = float(data["t"]), float(data["x"]), float(data["y"])
        frame = pose.frame_at(CUR["video"], t)
        if frame is None:
            return self.send(200, {"error": "Could not read that frame"})
        h, w = frame.shape[:2]
        rows = pose.people(frame, int((max(w, h) + 31) // 32 * 32))
        if not len(rows):
            return self.send(200, {"boxes": [], "error": "No person found in this frame. Try another moment."})
        boxes = rows[:, :4]
        inside = [(i, (b[2] - b[0]) * (b[3] - b[1])) for i, b in enumerate(boxes)
                  if b[0] - 10 <= x <= b[2] + 10 and b[1] - 10 <= y <= b[3] + 10]
        if inside:
            idx = min(inside, key=lambda z: z[1])[0]
        else:
            cx, cy = (boxes[:, 0] + boxes[:, 2]) / 2, (boxes[:, 1] + boxes[:, 3]) / 2
            idx = int(((cx - x) ** 2 + (cy - y) ** 2).argmin())
        sk = {"t": t, "box": boxes[idx].tolist(), "sig": rows[idx, 5:11].tolist()}
        PICK[CUR["video"]] = sk
        save_json(os.path.join(CUR["work"], "skater.json"), sk)
        return self.send(200, {"boxes": boxes.tolist(), "chosen": idx})


class Server(ThreadingHTTPServer):
    """The browser drops video requests on every seek, at any point of the
    request: those disconnects are normal and are not printed. Any other error
    still prints its traceback."""

    def handle_error(self, request, client_address):
        if isinstance(sys.exc_info()[1], ConnectionError):
            return
        super().handle_error(request, client_address)


def free_port(start=8765):
    for port in range(start, start + 20):
        with socket.socket() as s:
            try:
                s.bind(("127.0.0.1", port))
                return port
            except OSError:
                continue
    return 0


def main():
    port = free_port()
    srv = Server(("127.0.0.1", port), Handler)
    url = f"http://127.0.0.1:{port}/"
    print("Oscar Video Analyzer")
    print(f"Open {url} (it opens by itself). Close this window or press Ctrl-C to quit.")
    if "--no-browser" not in sys.argv:
        threading.Timer(0.5, lambda: webbrowser.open(url)).start()
    try:
        srv.serve_forever()
    except KeyboardInterrupt:
        pass


if __name__ == "__main__":
    main()
