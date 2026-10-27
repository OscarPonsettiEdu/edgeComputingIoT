#!/usr/bin/env python3
"""Finestra per scegliere un CSV IceSense e disegnare accelerometro e giroscopio."""

from __future__ import annotations

import os
import subprocess
import tkinter as tk
from pathlib import Path
from tkinter import filedialog

import matplotlib

matplotlib.use("TkAgg")
import pandas as pd
from matplotlib.backends.backend_tkagg import FigureCanvasTkAgg, NavigationToolbar2Tk
from matplotlib.figure import Figure

HERE = Path(__file__).resolve().parent
LOG_ROOT = HERE.parent if (HERE.parent / "bin_to_csv_converter.py").is_file() else HERE

BG = "#0c1218"
CARD = "#16202b"
INK = "#e7f2f8"
MUTED = "#8ea3b5"
ICE = "#8fd4ff"
INK_ON_ICE = "#08202c"
OK = "#9ee6c3"
DANGER = "#ff9b8e"
LINE = "#243440"
FONT = "Avenir Next"
COLUMNS = ("t_s", "ax_g", "ay_g", "az_g", "gx_dps", "gy_dps", "gz_dps")


def load_session(path: Path) -> tuple[pd.DataFrame, str]:
    note = ""
    with path.open(encoding="utf-8", errors="replace") as handle:
        first = handle.readline().strip()
    if first.startswith("#"):
        note = first[1:].strip()
    frame = pd.read_csv(path, comment="#")
    frame.columns = frame.columns.str.strip()
    missing = [name for name in COLUMNS if name not in frame.columns]
    if missing:
        raise ValueError("Nel CSV mancano: " + ", ".join(missing))
    if frame.empty:
        raise ValueError("Il CSV non ha campioni.")
    return frame, note


def build_figure(frame: pd.DataFrame) -> Figure:
    figure = Figure(figsize=(11, 6.6), layout="tight")
    time = frame["t_s"]
    accel = figure.add_subplot(2, 1, 1)
    accel.plot(time, frame["ax_g"], label="ax")
    accel.plot(time, frame["ay_g"], label="ay")
    accel.plot(time, frame["az_g"], label="az")
    accel.set_title("Accelerometro (g)")
    accel.set_ylabel("Forza (g)")
    accel.legend(loc="upper right")
    accel.grid(True)

    gyro = figure.add_subplot(2, 1, 2)
    gyro.plot(time, frame["gx_dps"], label="gx")
    gyro.plot(time, frame["gy_dps"], label="gy")
    gyro.plot(time, frame["gz_dps"], label="gz")
    gyro.set_title("Giroscopio (dps)")
    gyro.set_ylabel("Rotazione (dps)")
    gyro.set_xlabel("Tempo (secondi)")
    gyro.legend(loc="upper right")
    gyro.grid(True)
    return figure


class Chart(tk.Toplevel):
    def __init__(self, master: tk.Misc) -> None:
        super().__init__(master)
        self.title("Grafico IMU")
        self.configure(bg=BG)
        self.geometry("1080x760")
        self.minsize(720, 520)
        self._figure: Figure | None = None
        self.note = tk.Label(
            self,
            text="",
            bg=BG,
            fg=MUTED,
            font=(FONT, 11),
            anchor="w",
            justify="left",
            wraplength=1000,
        )
        self.note.pack(fill="x", padx=12, pady=(10, 0))
        self.holder = tk.Frame(self, bg=BG)
        self.holder.pack(fill="both", expand=True)

    def show(self, figure: Figure, title: str, note: str) -> None:
        self.title(title)
        self.note.configure(text=note)
        for child in self.holder.winfo_children():
            child.destroy()
        if self._figure is not None:
            self._figure.clf()
        self._figure = figure
        canvas = FigureCanvasTkAgg(figure, master=self.holder)
        canvas.draw()
        toolbar = NavigationToolbar2Tk(canvas, self.holder, pack_toolbar=False)
        toolbar.update()
        canvas.get_tk_widget().pack(side="top", fill="both", expand=True)
        toolbar.pack(side="bottom", fill="x")
        self.deiconify()
        self.lift()


class Plotter(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("mpu_plot")
        self.configure(bg=BG)
        self.minsize(480, 420)
        self.geometry("520x460")
        self.files: list[Path] = []
        self.chart: Chart | None = None

        shell = tk.Frame(self, bg=BG, padx=28, pady=26)
        shell.pack(fill="both", expand=True)

        tk.Label(shell, text="ICESENSE", bg=BG, fg=ICE, font=(FONT, 11)).pack(anchor="w")
        tk.Label(shell, text="Grafico IMU", bg=BG, fg=INK, font=(FONT, 28)).pack(anchor="w", pady=(2, 6))
        tk.Label(
            shell,
            text="Scegli il CSV della sessione, poi disegna accelerometro e giroscopio.",
            bg=BG,
            fg=MUTED,
            font=(FONT, 13),
            wraplength=460,
            justify="left",
        ).pack(anchor="w", pady=(0, 18))

        card = tk.Frame(shell, bg=CARD, padx=16, pady=16, highlightthickness=1, highlightbackground=LINE)
        card.pack(fill="both", expand=True)
        tk.Label(card, text="Log", bg=CARD, fg=MUTED, font=(FONT, 12)).pack(anchor="w", pady=(0, 8))

        listing = tk.Frame(card, bg=CARD)
        listing.pack(fill="both", expand=True)
        self.list = tk.Listbox(
            listing,
            bg=BG,
            fg=INK,
            selectbackground=ICE,
            selectforeground=INK_ON_ICE,
            relief="flat",
            highlightthickness=1,
            highlightbackground=LINE,
            highlightcolor=ICE,
            font=(FONT, 13),
            activestyle="none",
            borderwidth=0,
            height=8,
        )
        scroll = tk.Scrollbar(listing, command=self.list.yview)
        self.list.configure(yscrollcommand=scroll.set)
        self.list.pack(side="left", fill="both", expand=True)
        scroll.pack(side="right", fill="y")
        self.list.bind("<Double-Button-1>", lambda _event: self.plot())

        self._button(shell, "Scegli un altro file…", self.pick_file).pack(fill="x", pady=(14, 0))
        self._button(shell, "Disegna grafico", self.plot, primary=True).pack(fill="x", pady=(10, 10))
        self.status = tk.Label(
            shell,
            text="",
            bg=BG,
            fg=MUTED,
            font=(FONT, 13),
            anchor="w",
            justify="left",
            wraplength=460,
        )
        self.status.pack(fill="x")

        self.refresh()
        self.after(100, self._center)
        self.after(200, self.bring_forward)

    def refresh(self) -> None:
        self.files = sorted(path for path in LOG_ROOT.rglob("*.csv") if path.is_file())
        self.list.delete(0, "end")
        for path in self.files:
            self.list.insert("end", str(path.relative_to(LOG_ROOT)))
        if self.files:
            self.list.selection_set(0)
            self.list.activate(0)
        else:
            self.status.configure(text="Nessun CSV in log/. Scegline uno.", fg=MUTED)

    def _button(self, parent: tk.Misc, text: str, command, primary: bool = False) -> tk.Label:
        label = tk.Label(
            parent,
            text=text,
            bg=ICE if primary else "#1c3c52",
            fg=INK_ON_ICE if primary else INK,
            font=(FONT, 14 if primary else 13),
            padx=14,
            pady=8,
            cursor="pointinghand",
        )
        label.bind("<Button-1>", lambda _event: command())
        return label

    def _center(self) -> None:
        self.update_idletasks()
        width = self.winfo_width()
        height = self.winfo_height()
        x = max(0, (self.winfo_screenwidth() - width) // 2)
        y = max(0, (self.winfo_screenheight() - height) // 2)
        self.geometry(f"{width}x{height}+{x}+{y}")

    def bring_forward(self) -> None:
        self.lift()
        self.attributes("-topmost", True)
        self.after(400, lambda: self.attributes("-topmost", False))
        self.focus_force()
        subprocess.run(
            [
                "osascript",
                "-e",
                f'tell application "System Events" to set frontmost of (first process whose unix id is {os.getpid()}) to true',
            ],
            check=False,
            capture_output=True,
        )

    def pick_file(self) -> None:
        chosen = filedialog.askopenfilename(
            parent=self,
            title="Scegli il CSV",
            initialdir=LOG_ROOT,
            filetypes=[("CSV", "*.csv"), ("Tutti i file", "*.*")],
        )
        if not chosen:
            return
        path = Path(chosen)
        if path not in self.files:
            self.files.append(path)
            label = str(path.relative_to(LOG_ROOT)) if path.is_relative_to(LOG_ROOT) else str(path)
            self.list.insert("end", label)
        index = self.files.index(path)
        self.list.selection_clear(0, "end")
        self.list.selection_set(index)
        self.list.see(index)
        self.status.configure(text="")

    def selected(self) -> Path | None:
        picked = self.list.curselection()
        if not picked:
            return None
        return self.files[picked[0]]

    def plot(self) -> None:
        path = self.selected()
        if path is None:
            self.status.configure(text="Scegli prima un file.", fg=DANGER)
            return
        if not path.is_file():
            self.status.configure(text="Quel file non c'è.", fg=DANGER)
            return
        try:
            frame, note = load_session(path)
        except (OSError, ValueError, pd.errors.ParserError) as exc:
            self.status.configure(text=str(exc) or "CSV non leggibile.", fg=DANGER)
            return
        if self.chart is None or not self.chart.winfo_exists():
            self.chart = Chart(self)
        self.chart.show(build_figure(frame), path.name, note)
        span = float(frame["t_s"].iloc[-1] - frame["t_s"].iloc[0])
        self.status.configure(text=f"{path.name} · {len(frame)} campioni · {span:.2f} s", fg=OK)


def main() -> None:
    Plotter().mainloop()


if __name__ == "__main__":
    main()
