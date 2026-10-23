#!/usr/bin/env python3
"""IceSense console for the Nano 33 IoT over USB.

Same controls as the Portenta page: minutes, disk space, rate, gyro and
accel preview, start, stop, download, delete. The NINA radio stays off;
samples arrive as framed USB packets and this script writes session.bin.
"""

from __future__ import annotations

import argparse
import queue
import shutil
import struct
import threading
import tkinter as tk
from pathlib import Path
from tkinter import filedialog, messagebox

MAGIC = b"\xa5\x5a"
FRAME_STATUS = 1
FRAME_PREVIEW = 2
FRAME_SAMPLES = 3
FRAME_HEADER = 4
FRAME_TRAILER = 5
FRAME_NAK = 6
CMD_START = 1
CMD_STOP = 2
CMD_CLEAR = 3

RATES = (833, 416, 208, 104)
HEADER = struct.Struct("<8s7H2B3I4I12s")
STATUS = struct.Struct("<4BHI II")
PREVIEW = struct.Struct("<6h")
SAMPLE = struct.Struct("<6h")
TRAILER = struct.Struct("<III4IB")
HEADER_BYTES = 64
ACCEL_LSB_PER_G = 2048.0
GYRO_DPS_PER_LSB = 0.070

BG = "#0c1218"
CARD = "#16202a"
INK = "#e7f2f8"
MUTED = "#8ea3b5"
ICE = "#8fd4ff"
OK = "#9ee6c3"
DANGER = "#ff9b8e"
LINE = "#243240"


def frame(kind: int, payload: bytes = b"") -> bytes:
    return bytes([0xA5, 0x5A, kind, len(payload) & 0xFF, (len(payload) >> 8) & 0xFF]) + payload


def pop_frames(buf: bytearray) -> list[tuple[int, bytes]]:
    frames: list[tuple[int, bytes]] = []
    while True:
        start = buf.find(MAGIC)
        if start < 0:
            if len(buf) > 1:
                del buf[:-1]
            break
        if start:
            del buf[:start]
        if len(buf) < 5:
            break
        kind = buf[2]
        length = buf[3] | (buf[4] << 8)
        if length > 400:
            del buf[0]
            continue
        if len(buf) < 5 + length:
            break
        payload = bytes(buf[5 : 5 + length])
        del buf[: 5 + length]
        frames.append((kind, payload))
    return frames


def minutes_left(free_bytes: int, hz: int) -> float:
    if hz <= 0:
        return 0.0
    return free_bytes / (12 * hz) / 60


def parse_status(payload: bytes) -> dict:
    sensor, whoami, logging, ready, odr, samples, overflow, sent = struct.unpack("<4BHI II", payload)
    return {
        "sensor": sensor,
        "whoami": whoami,
        "logging": logging,
        "ready": ready,
        "odr": odr,
        "samples": samples,
        "overflow": overflow,
        "bytes_sent": sent,
    }


def self_test() -> None:
    assert abs(minutes_left(12 * 416 * 60, 416) - 1.0) < 1e-9
    buf = bytearray()
    buf.extend(b"\x00\xff")
    buf.extend(frame(FRAME_STATUS, STATUS.pack(1, 0x69, 0, 0, 416, 0, 0, 0)))
    preview = PREVIEW.pack(0, 0, 2048, 1000, 0, 0)
    buf.extend(frame(FRAME_PREVIEW, preview))
    chunk = struct.pack("<IH", 0, 1) + SAMPLE.pack(0, 0, 2048, 0, 0, 0)
    buf.extend(frame(FRAME_SAMPLES, chunk))
    frames = pop_frames(buf)
    assert [kind for kind, _ in frames] == [FRAME_STATUS, FRAME_PREVIEW, FRAME_SAMPLES]
    status = parse_status(frames[0][1])
    assert status["whoami"] == 0x69 and status["odr"] == 416
    ax, ay, az, gx, gy, gz = PREVIEW.unpack(frames[1][1])
    assert abs(az / ACCEL_LSB_PER_G - 1.0) < 1e-6
    assert abs(gx * GYRO_DPS_PER_LSB - 70.0) < 1e-6
    assert len(buf) == 0
    print("self-test ok")


class App(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("IceSense")
        self.configure(bg=BG)
        self.geometry("460x860")
        self.minsize(420, 760)
        self.session_path = Path(__file__).resolve().parent / "session.bin"
        self.selected = 416
        self.connected = False
        self.logging = False
        self.samples = 0
        self.overflow = 0
        self.whoami = 0
        self.sensor_ok = False
        self.nak = ""
        self.written = 0
        self.holes = [0xFFFFFFFF] * 4
        self.hist = {"x": [], "y": [], "z": []}
        self.preview = (0.0, 0.0, 0.0, 0.0, 0.0, 0.0)
        self.rx = bytearray()
        self.events: queue.Queue = queue.Queue()
        self.serial = None
        self.reader: threading.Thread | None = None
        self.alive = False
        self._build()
        self.after(50, self._poll)
        self.protocol("WM_DELETE_WINDOW", self._close)

    def _build(self) -> None:
        pad = {"padx": 18, "pady": 0}
        tk.Label(self, text="ICESENSE", fg=ICE, bg=BG, font=("Avenir Next", 11)).pack(anchor="w", **pad, pady=(18, 0))
        top = tk.Frame(self, bg=BG)
        top.pack(fill="x", padx=18, pady=(8, 0))
        self.link = tk.Label(top, text="●  Cavo staccato", fg=DANGER, bg=BG, font=("Avenir Next", 14, "bold"))
        self.link.pack(side="left")
        self.port = tk.StringVar()
        self.ports = tk.OptionMenu(top, self.port, "")
        self.ports.configure(bg=CARD, fg=INK, highlightthickness=0, font=("Avenir Next", 11))
        self.ports.pack(side="right")
        self._refresh_ports()
        self.minutes = tk.Label(self, text="–", fg=INK, bg=BG, font=("Avenir Next", 64))
        self.minutes.pack(anchor="w", padx=18)
        tk.Label(self, text="minuti di log", fg=MUTED, bg=BG, font=("Avenir Next", 14)).pack(anchor="w", padx=18)

        card = tk.Frame(self, bg=CARD, highlightbackground=LINE, highlightthickness=1)
        card.pack(fill="x", padx=18, pady=(16, 0))
        row = tk.Frame(card, bg=CARD)
        row.pack(fill="x", padx=14, pady=(12, 0))
        tk.Label(row, text="Disco", fg=MUTED, bg=CARD, font=("Avenir Next", 13)).pack(side="left")
        self.space = tk.Label(row, text="–", fg=INK, bg=CARD, font=("Avenir Next", 13, "bold"))
        self.space.pack(side="right")
        self.bar_bg = tk.Canvas(card, height=8, bg="#163040", highlightthickness=0)
        self.bar_bg.pack(fill="x", padx=14, pady=(10, 0))
        self.bar = self.bar_bg.create_rectangle(0, 0, 0, 8, fill=ICE, width=0)
        self.hint = tk.Label(card, text="Disco del PC, accanto allo script", fg=MUTED, bg=CARD, font=("Avenir Next", 12))
        self.hint.pack(anchor="w", padx=14, pady=(8, 12))

        rates = tk.Frame(self, bg=CARD, highlightbackground=LINE, highlightthickness=1)
        rates.pack(fill="x", padx=18, pady=(12, 0))
        inner = tk.Frame(rates, bg=CARD)
        inner.pack(fill="x", padx=10, pady=10)
        self.rate_buttons = {}
        for hz in RATES:
            button = tk.Button(
                inner,
                text=str(hz),
                command=lambda value=hz: self._select(value),
                bg=ICE if hz == self.selected else CARD,
                fg="#08202c" if hz == self.selected else INK,
                activebackground=ICE,
                relief="flat",
                font=("Avenir Next", 14, "bold"),
                height=2,
            )
            button.pack(side="left", expand=True, fill="x", padx=4)
            self.rate_buttons[hz] = button

        preview = tk.Frame(self, bg=CARD, highlightbackground=LINE, highlightthickness=1)
        preview.pack(fill="x", padx=18, pady=(12, 0))
        tk.Label(preview, text="Giroscopio", fg=INK, bg=CARD, font=("Avenir Next", 14, "bold")).pack(anchor="w", padx=14, pady=(12, 0))
        self.gyro_labels = {}
        self.gyro_canvas = {}
        self.gyro_lines = {}
        for name in ("X", "Y", "Z"):
            row = tk.Frame(preview, bg=CARD)
            row.pack(fill="x", padx=14, pady=2)
            tk.Label(row, text=name, fg=MUTED, bg=CARD, width=2, font=("Avenir Next", 13)).pack(side="left")
            label = tk.Label(row, text="0,0", fg=INK, bg=CARD, width=8, anchor="w", font=("Avenir Next", 13))
            label.pack(side="left")
            canvas = tk.Canvas(row, height=36, bg=CARD, highlightthickness=0)
            canvas.pack(side="left", fill="x", expand=True)
            self.gyro_labels[name] = label
            self.gyro_canvas[name] = canvas
            self.gyro_lines[name] = canvas.create_line(0, 18, 10, 18, fill=ICE, width=2)
        tk.Label(preview, text="Accelerometro", fg=MUTED, bg=CARD, font=("Avenir Next", 13)).pack(anchor="w", padx=14, pady=(8, 0))
        accel = tk.Frame(preview, bg=CARD)
        accel.pack(fill="x", padx=14, pady=(4, 12))
        self.accel_labels = {}
        for name in ("X", "Y", "Z"):
            box = tk.Frame(accel, bg="#121a22")
            box.pack(side="left", expand=True, fill="x", padx=3)
            tk.Label(box, text=name, fg=MUTED, bg="#121a22", font=("Avenir Next", 11)).pack(anchor="w", padx=8, pady=(6, 0))
            label = tk.Label(box, text="0,00 g", fg=INK, bg="#121a22", font=("Avenir Next", 16))
            label.pack(anchor="w", padx=8, pady=(0, 8))
            self.accel_labels[name] = label

        self.banner = tk.Label(self, text="", fg=DANGER, bg="#2a1c1c", font=("Avenir Next", 12), wraplength=400, justify="left")
        self.actions = tk.Frame(self, bg=BG)
        self.actions.pack(fill="x", padx=18, pady=(14, 0))
        self.start_btn = self._action("Avvia", ICE, "#08202c", self._start)
        self.stop_btn = self._action("Stop", CARD, ICE, self._stop)
        self.save_btn = self._action("Scarica", OK, "#08202c", self._save)
        self.erase_btn = self._action("Cancella", CARD, MUTED, self._erase)
        self.meta = tk.Label(self, text="In attesa", fg=MUTED, bg=BG, font=("Avenir Next", 12))
        self.meta.pack(anchor="w", padx=18, pady=(10, 0))
        connect = tk.Frame(self, bg=BG)
        connect.pack(fill="x", padx=18, pady=(8, 16))
        tk.Button(connect, text="Collega", command=self._connect, bg=ICE, fg="#08202c", relief="flat", font=("Avenir Next", 13, "bold"), height=2).pack(side="left", expand=True, fill="x", padx=(0, 4))
        tk.Button(connect, text="Scollega", command=self._disconnect, bg=CARD, fg=INK, relief="flat", font=("Avenir Next", 13), height=2).pack(side="left", expand=True, fill="x", padx=(4, 0))
        self._paint()

    def _action(self, text: str, bg: str, fg: str, command) -> tk.Button:
        button = tk.Button(self.actions, text=text, command=command, bg=bg, fg=fg, relief="flat", font=("Avenir Next", 15, "bold"), height=2)
        button.pack(fill="x", pady=4)
        return button

    def _refresh_ports(self) -> None:
        try:
            from serial.tools import list_ports
        except ImportError:
            self.port.set("manca pyserial")
            return
        found = list(list_ports.comports())
        found.sort(key=lambda item: 0 if item.vid == 0x2341 else 1)
        menu = self.ports["menu"]
        menu.delete(0, "end")
        if not found:
            self.port.set("nessuna porta")
            return
        for item in found:
            label = f"{item.device}  {item.description}"
            menu.add_command(label=label, command=lambda value=item.device: self.port.set(value))
        self.port.set(found[0].device)

    def _select(self, hz: int) -> None:
        if self.logging:
            return
        self.selected = hz
        for rate, button in self.rate_buttons.items():
            on = rate == hz
            button.configure(bg=ICE if on else CARD, fg="#08202c" if on else INK)
        self._paint()

    def _connect(self) -> None:
        self._disconnect()
        self._refresh_ports()
        port = self.port.get()
        if not port or port.startswith("nessuna") or port.startswith("manca"):
            self.nak = "Nessuna porta seriale."
            self._paint()
            return
        try:
            import serial
        except ImportError:
            self.nak = "Installa pyserial: pip install -r tools/requirements.txt"
            self._paint()
            return
        try:
            self.serial = serial.Serial(port, 115200, timeout=0.05)
        except Exception as exc:
            self.nak = str(exc)
            self._paint()
            return
        self.alive = True
        self.rx.clear()
        self.reader = threading.Thread(target=self._read_loop, daemon=True)
        self.reader.start()
        self.link.configure(text="●  Connessione…", fg=MUTED)

    def _disconnect(self) -> None:
        self.alive = False
        handle = self.serial
        self.serial = None
        if handle is not None:
            try:
                handle.close()
            except Exception:
                pass
        self.connected = False
        self.link.configure(text="●  Cavo staccato", fg=DANGER)
        self._paint()

    def _read_loop(self) -> None:
        handle = self.serial
        while self.alive and handle is not None:
            try:
                data = handle.read(1024)
            except Exception:
                self.events.put(("dead", None))
                return
            if data:
                self.events.put(("bytes", data))

    def _send(self, kind: int, payload: bytes = b"") -> None:
        handle = self.serial
        if handle is None:
            return
        try:
            handle.write(frame(kind, payload))
        except Exception as exc:
            self.nak = str(exc)
            self._disconnect()

    def _start(self) -> None:
        if not self.connected or self.logging or not self.sensor_ok:
            return
        if self.session_path.exists() and self.session_path.stat().st_size > 0:
            self.nak = "Scarica o cancella il log prima di una nuova sessione."
            self._paint()
            return
        self.samples = 0
        self.overflow = 0
        self.written = 0
        self.holes = [0xFFFFFFFF] * 4
        self.nak = ""
        self._send(CMD_START, struct.pack("<H", self.selected))

    def _stop(self) -> None:
        if self.logging:
            self._send(CMD_STOP)

    def _save(self) -> None:
        if not self._file_ready():
            return
        dest = filedialog.asksaveasfilename(
            title="Scarica session.bin",
            defaultextension=".bin",
            initialfile="session.bin",
            filetypes=[("Sessione", "*.bin")],
        )
        if dest:
            shutil.copy2(self.session_path, dest)

    def _erase(self) -> None:
        if self.logging or not self.session_path.exists():
            return
        if not messagebox.askyesno("IceSense", "Cancellare il log sul PC?"):
            return
        self.session_path.unlink(missing_ok=True)
        self.samples = 0
        self.overflow = 0
        self.written = 0
        self._send(CMD_CLEAR)
        self._paint()

    def _file_ready(self) -> bool:
        return (not self.logging) and self.session_path.exists() and self.session_path.stat().st_size > HEADER_BYTES

    def _poll(self) -> None:
        while True:
            try:
                kind, payload = self.events.get_nowait()
            except queue.Empty:
                break
            if kind == "dead":
                self.connected = False
                self.logging = False
                self.link.configure(text="●  Cavo staccato", fg=DANGER)
                self.nak = "Collegamento USB interrotto."
            elif kind == "bytes":
                self.rx.extend(payload)
                for frame_kind, body in pop_frames(self.rx):
                    self._on_frame(frame_kind, body)
        self._paint()
        self.after(50, self._poll)

    def _on_frame(self, kind: int, body: bytes) -> None:
        self.connected = True
        self.link.configure(text="●  Collegato", fg=OK)
        if kind == FRAME_STATUS and len(body) == STATUS.size:
            status = parse_status(body)
            self.sensor_ok = status["sensor"] == 1 and status["whoami"] == 0x69
            self.whoami = status["whoami"]
            self.logging = status["logging"] == 1
            self.samples = status["samples"]
            self.overflow = status["overflow"]
            if self.logging:
                self.selected = status["odr"] or self.selected
        elif kind == FRAME_PREVIEW and len(body) == PREVIEW.size:
            ax, ay, az, gx, gy, gz = PREVIEW.unpack(body)
            self.preview = (
                ax / ACCEL_LSB_PER_G,
                ay / ACCEL_LSB_PER_G,
                az / ACCEL_LSB_PER_G,
                gx * GYRO_DPS_PER_LSB,
                gy * GYRO_DPS_PER_LSB,
                gz * GYRO_DPS_PER_LSB,
            )
            for key, value in zip(("x", "y", "z"), self.preview[3:]):
                self.hist[key].append(value)
                del self.hist[key][:-30]
        elif kind == FRAME_HEADER and len(body) == HEADER_BYTES:
            self.session_path.write_bytes(body)
            self.written = 0
        elif kind == FRAME_SAMPLES and len(body) >= 6:
            first, count = struct.unpack_from("<IH", body, 0)
            raw = body[6:]
            if count == 0 or len(raw) != count * 12:
                return
            if self.written != first:
                self._remember_hole(self.written)
            with self.session_path.open("ab") as handle:
                handle.write(raw)
            self.written += count
            self._patch_header()
        elif kind == FRAME_TRAILER and len(body) == TRAILER.size:
            samples, overflow, _drops, h0, h1, h2, h3, clean = TRAILER.unpack(body)
            self.samples = samples
            self.overflow = overflow
            self.holes = [h0, h1, h2, h3]
            self.logging = False
            self._patch_header(clean=clean)
        elif kind == FRAME_NAK:
            self.nak = body.decode("utf-8", "replace")

    def _remember_hole(self, index: int) -> None:
        for slot, value in enumerate(self.holes):
            if value == 0xFFFFFFFF:
                self.holes[slot] = index
                return

    def _patch_header(self, clean: int | None = None) -> None:
        if not self.session_path.exists() or self.session_path.stat().st_size < HEADER_BYTES:
            return
        with self.session_path.open("r+b") as handle:
            blob = handle.read(HEADER_BYTES)
            fields = list(HEADER.unpack(blob))
            fields[11] = self.written
            fields[12] = self.overflow
            if clean is not None:
                fields[9] = clean
            for slot in range(4):
                fields[13 + slot] = self.holes[slot]
            handle.seek(0)
            handle.write(HEADER.pack(*fields))

    def _paint(self) -> None:
        usage = shutil.disk_usage(self.session_path.parent)
        free = usage.free
        total = usage.total
        file_size = self.session_path.stat().st_size if self.session_path.exists() else 0
        hz = self.selected
        left = minutes_left(free, hz)
        text = f"{left:.1f}".replace(".", ",")
        if len(text) > 7:
            text = f"{int(left)}"
        self.minutes.configure(text=text)
        self.space.configure(text=f"{free / 1048576:.1f} MB liberi di {total / 1048576:.0f} MB".replace(".", ","))
        width = self.bar_bg.winfo_width()
        used = 0 if total == 0 else max(0.0, min(1.0, 1 - free / total))
        self.bar_bg.coords(self.bar, 0, 0, max(1, width * used), 8)
        if not self.logging and file_size > HEADER_BYTES:
            extra = minutes_left(free + file_size, hz)
            self.hint.configure(text=f"Se cancelli il log: {extra:.1f} min".replace(".", ","))
        elif self.logging:
            self.hint.configure(text="Frequenza bloccata per questa sessione")
        else:
            self.hint.configure(text="Disco del PC, accanto allo script")
        for rate, button in self.rate_buttons.items():
            button.configure(state="disabled" if self.logging else "normal")
            if rate == self.selected:
                button.configure(bg=ICE, fg="#08202c")
        ax, ay, az, gx, gy, gz = self.preview
        for name, value, key in (("X", gx, "x"), ("Y", gy, "y"), ("Z", gz, "z")):
            self.gyro_labels[name].configure(text=f"{value:.1f}".replace(".", ","))
            self._spark(name, self.hist[key])
        for name, value in (("X", ax), ("Y", ay), ("Z", az)):
            self.accel_labels[name].configure(text=f"{value:.2f} g".replace(".", ","))
        ready = self._file_ready()
        self._enable(self.start_btn, self.connected and self.sensor_ok and not self.logging and not ready)
        self._enable(self.stop_btn, self.logging)
        self._enable(self.save_btn, ready)
        self._enable(self.erase_btn, (not self.logging) and file_size > 0)
        banner = self._banner_text()
        if banner:
            self.banner.configure(text=banner)
            self.banner.pack(fill="x", padx=18, pady=(12, 0), before=self.actions)
        else:
            self.banner.pack_forget()
        state = "In registrazione" if self.logging else ("File pronto" if ready else "In attesa")
        who = f"WHO_AM_I 0x{self.whoami:02X}" if self.whoami else "sensore in attesa"
        self.meta.configure(text=f"{state}  ·  {self.samples} campioni  ·  {hz} Hz  ·  {who}")

    def _banner_text(self) -> str:
        if self.nak:
            return self.nak
        if self.connected and self.whoami not in (0, 0x69):
            return f"WHO_AM_I 0x{self.whoami:02X}: IMU diverso, log non avviato."
        if self.connected and not self.sensor_ok and self.whoami == 0:
            return "Sensore non trovato. WHO_AM_I atteso 0x69."
        if self.overflow:
            return f"Buchi nella FIFO: {self.overflow}"
        return ""

    def _spark(self, name: str, values: list[float]) -> None:
        canvas = self.gyro_canvas[name]
        width = max(canvas.winfo_width(), 20)
        height = 36
        peak = 20.0
        for value in values:
            peak = max(peak, abs(value))
        if len(values) < 2:
            points = [0, height / 2, width, height / 2]
        else:
            points = []
            for index, value in enumerate(values):
                x = index / (len(values) - 1) * width
                y = height / 2 - (value / peak) * (height / 2 - 3)
                points.extend((x, y))
        canvas.coords(self.gyro_lines[name], *points)

    def _enable(self, button: tk.Button, enabled: bool) -> None:
        button.configure(state="normal" if enabled else "disabled")

    def _close(self) -> None:
        self._disconnect()
        self.destroy()


def main() -> None:
    parser = argparse.ArgumentParser(description="Console USB di IceSense per la Nano 33 IoT")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    App().mainloop()


if __name__ == "__main__":
    main()
