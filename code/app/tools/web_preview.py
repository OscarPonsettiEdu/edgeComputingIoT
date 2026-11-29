#!/usr/bin/env python3
"""Preview the phone page on the computer, without flashing.

It serves web/ as it is (index.html, style.css, app.js) and answers the board's
requests (/status, /report, /events, /preview, /report.json, the buttons). Edit a file in
web/, reload the browser, see the change.

  python3 tools/web_preview.py                         sample report, results
  python3 tools/web_preview.py report.json             any full report: tools/reports/...
  python3 tools/web_preview.py --state training        ready, waiting, training, results
  python3 tools/web_preview.py --play 20               replays the training 20x faster
  python3 tools/web_preview.py --raw                   a firmware flashed with raw
  python3 tools/web_preview.py --board 192.168.4.1     data from the real board

Then open http://localhost:8000 (a narrow window for the phone layout, a
wide one for the computer layout). --port changes the port.

A full report has the summary and the events grouped by kind: "pauses",
"spins", "jumps", "falls". The sender saves one in tools/reports/ after every
log, and web/sample_report.json is a real one (session 2 + session 3 logs 6
and 12, 10 min, from the board).
"""

from __future__ import annotations

import argparse
import json
import time
import urllib.request
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
TYPES = {".html": "text/html; charset=utf-8", ".css": "text/css; charset=utf-8",
         ".js": "text/javascript; charset=utf-8", ".json": "application/json"}
KINDS = (("p", "pauses"), ("s", "spins"), ("j", "jumps"), ("f", "falls"))
API = ("/status", "/report", "/events", "/preview", "/start", "/new", "/stop", "/reboot", "/poweroff", "/raw",
       "/report.json")


class Board:
    """The board's answers, built from one full report."""

    def __init__(self, report: dict, state: str, play: float, raw: bool = False):
        self.full = report
        self.raw = raw
        self.state = state
        self.play = play
        self.t0 = time.time()
        self.events = sorted(
            (dict({"k": k}, **e) for k, name in KINDS for e in report.get(name, [])),
            key=lambda e: e.get("t", 0))

    def clock(self) -> float:
        """Training seconds shown: all of it, or the replay so far."""
        dur = float(self.full.get("dur_s", 0))
        if not self.play:
            return dur
        return min(dur, (time.time() - self.t0) * self.play)

    def phase(self) -> str:
        if self.play:
            return "training" if self.clock() < float(self.full.get("dur_s", 0)) else "results"
        return self.state

    def visible(self) -> list:
        now = self.clock()
        return [e for e in self.events if e.get("t", 0) + e.get("dur", 0) <= now]

    def status(self) -> str:
        phase = self.phase()
        waiting = phase == "waiting"
        state = "training" if waiting else phase
        fed = int(self.clock() * 500) if state == "training" else 0
        raw_bytes = 64 + int(self.clock() * 500) * 12 if self.raw and phase != "ready" else 0
        return (f"state={state}\nm4=1\nm7=1\nsensor=1\nusb=0\nlive=1\nflash=1\nwaiting={int(waiting)}\n"
                f"fed={fed}\nraw={int(self.raw)}\nraw_bytes={raw_bytes}\nraw_note=\nsid=7\ntap_end=0\n")

    def summary(self) -> dict:
        if self.phase() == "ready":
            return {"sid": 0, "closed": False, "dur_s": 0, "events": 0}
        out = {k: v for k, v in self.full.items() if k not in dict(KINDS).values()}
        shown = self.visible()
        dur = float(self.full.get("dur_s", 0)) or 1
        now = self.clock()
        if self.play:
            share = now / dur
            out.update(dur_s=round(now, 2), closed=self.phase() == "results",
                       active_s=round(float(self.full.get("active_s", 0)) * share, 2),
                       still_s=round(float(self.full.get("still_s", 0)) * share, 2),
                       strides=int(int(self.full.get("strides", 0)) * share))
            step = float(self.full.get("cadence", {}).get("s", 10)) or 10
            n = self.full.get("cadence", {}).get("n", [])
            out["cadence"] = {"s": step, "n": n[:int(now // step) + 1]}
        out["counts"] = {name: sum(1 for e in shown if e["k"] == k) for k, name in KINDS}
        out["events"] = len(shown)
        out["sid"] = 7
        return out

    def page(self, start: int) -> dict:
        shown = self.visible()
        return {"sid": 7, "from": start, "total": len(shown), "ev": shown[start:start + 25]}


class Handler(BaseHTTPRequestHandler):
    board: Board | None = None
    remote: str | None = None

    def log_message(self, *args):
        pass

    def send(self, code: int, body: bytes, kind: str) -> None:
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def forward(self, method: str) -> None:
        req = urllib.request.Request(self.remote + self.path, method=method, data=b"" if method == "POST" else None)
        try:
            with urllib.request.urlopen(req, timeout=5) as res:
                self.send(res.status, res.read(), res.headers.get("Content-Type", "text/plain"))
        except Exception as exc:  # noqa: BLE001
            self.send(502, f"board: {exc}".encode(), "text/plain")

    def do_GET(self):
        path = self.path.split("?")[0]
        if path in API:
            if self.remote:
                return self.forward("GET")
            b = self.board
            if path == "/status":
                return self.send(200, b.status().encode(), "text/plain")
            if path == "/report":
                return self.send(200, json.dumps(b.summary()).encode(), "application/json")
            if path == "/events":
                start = int(self.path.split("from=")[1]) if "from=" in self.path else 0
                return self.send(200, json.dumps(b.page(start)).encode(), "application/json")
            if path == "/report.json":
                return self.send(200, json.dumps(b.full, indent=2).encode(), "application/json")
            if path == "/preview":
                return self.send(200, b"gx=0.12\ngy=-0.20\ngz=0.31\n", "text/plain")
            return self.send(404, b"not in the preview", "text/plain")
        name = "index.html" if path == "/" else path.lstrip("/")
        file = (WEB / name).resolve()
        if WEB not in file.parents or not file.is_file():
            return self.send(404, b"not found", "text/plain")
        self.send(200, file.read_bytes(), TYPES.get(file.suffix, "application/octet-stream"))

    def do_POST(self):
        if self.remote:
            return self.forward("POST")
        replies = {"/start": "Training started", "/new": "Training started", "/stop": "Training stopped",
                   "/reboot": "rebooting", "/poweroff": "powering off"}
        self.send(200, replies.get(self.path, "not in the preview").encode(), "text/plain")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("report", nargs="?", default=str(WEB / "sample_report.json"))
    parser.add_argument("--state", default="results", choices=("ready", "waiting", "training", "results", "interrupted"))
    parser.add_argument("--play", type=float, default=0, help="replay the training this many times faster")
    parser.add_argument("--board", help="address of the real board, e.g. 192.168.4.1")
    parser.add_argument("--raw", action="store_true", help="the board keeps the raw log (the file is not served)")
    parser.add_argument("--port", type=int, default=8000)
    args = parser.parse_args()
    if args.board:
        Handler.remote = args.board if args.board.startswith("http") else "http://" + args.board
        print(f"Data from {Handler.remote}")
    else:
        Handler.board = Board(json.loads(Path(args.report).read_text()), args.state, args.play, args.raw)
        print(f"Report {args.report}, " + (f"replay {args.play:g}x" if args.play else f"state {args.state}"))
    print(f"Open http://localhost:{args.port}")
    ThreadingHTTPServer(("127.0.0.1", args.port), Handler).serve_forever()


if __name__ == "__main__":
    main()
