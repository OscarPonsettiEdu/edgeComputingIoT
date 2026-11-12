#!/usr/bin/env python3
"""Finestra per convertire un session.bin IceSense in CSV."""

from __future__ import annotations

import os
import subprocess
import sys
import tkinter as tk
from pathlib import Path
from tkinter import filedialog, messagebox

TOOLS = Path(__file__).resolve().parents[1] / "code" / "logger" / "tools"
sys.path.insert(0, str(TOOLS))

from session_to_csv import convert, load  # noqa: E402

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


class Converter(tk.Tk):
    def __init__(self) -> None:
        super().__init__()
        self.title("bin_to_csv_converter")
        self.configure(bg=BG)
        self.minsize(520, 430)
        self.geometry("560x460")
        self.here = Path(__file__).resolve().parent

        shell = tk.Frame(self, bg=BG, padx=28, pady=26)
        shell.pack(fill="both", expand=True)

        tk.Label(shell, text="ICESENSE", bg=BG, fg=ICE, font=(FONT, 11)).pack(anchor="w")
        tk.Label(
            shell,
            text="Da binario a CSV",
            bg=BG,
            fg=INK,
            font=(FONT, 28),
        ).pack(anchor="w", pady=(2, 6))
        tk.Label(
            shell,
            text="Il file sulla scheda resta binario. Qui ne fai una copia leggibile.",
            bg=BG,
            fg=MUTED,
            font=(FONT, 13),
            wraplength=500,
            justify="left",
        ).pack(anchor="w", pady=(0, 18))

        card = tk.Frame(shell, bg=CARD, padx=16, pady=16, highlightthickness=1, highlightbackground=LINE)
        card.pack(fill="x")

        self.bin_path = self._row(card, "File binario", "Scegli session.bin", self.pick_bin)
        self.csv_path = self._row(card, "CSV", "Dove salvarlo", self.pick_csv)
        self.detail = tk.Label(card, text="", bg=CARD, fg=MUTED, font=(FONT, 12), anchor="w", justify="left")
        self.detail.pack(fill="x", pady=(12, 0))

        self.convert_button = self._button(shell, "Converti", self.run_convert, primary=True)
        self.convert_button.pack(fill="x", pady=(18, 10))
        self.status = tk.Label(shell, text="", bg=BG, fg=MUTED, font=(FONT, 13), anchor="w", justify="left", wraplength=500)
        self.status.pack(fill="x")

        self.after(100, self._center)
        self.after(200, self.bring_forward)

    def _row(self, parent: tk.Frame, caption: str, browse: str, command) -> tk.Entry:
        tk.Label(parent, text=caption, bg=CARD, fg=MUTED, font=(FONT, 12)).pack(anchor="w", pady=(8, 4))
        line = tk.Frame(parent, bg=CARD)
        line.pack(fill="x")
        entry = tk.Entry(
            line,
            bg=BG,
            fg=INK,
            insertbackground=INK,
            relief="flat",
            font=(FONT, 13),
            highlightthickness=1,
            highlightbackground=LINE,
            highlightcolor=ICE,
        )
        entry.pack(side="left", fill="x", expand=True, ipady=7, padx=(0, 8))
        self._button(line, browse, command).pack(side="right")
        return entry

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

        def invoke(_event=None) -> None:
            command()

        label.bind("<Button-1>", invoke)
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

    def pick_bin(self) -> None:
        chosen = filedialog.askopenfilename(
            parent=self,
            title="Scegli il file binario",
            initialdir=self.here,
            filetypes=[("Sessione IceSense", "*.bin"), ("Tutti i file", "*.*")],
        )
        if not chosen:
            return
        self.bin_path.delete(0, "end")
        self.bin_path.insert(0, chosen)
        suggested = Path(chosen).with_suffix(".csv")
        if not self.csv_path.get().strip():
            self.csv_path.insert(0, str(suggested))
        self.detail.configure(text=self.describe(Path(chosen)), fg=MUTED)
        self.status.configure(text="")

    def pick_csv(self) -> None:
        current = self.csv_path.get().strip()
        initial = Path(current).parent if current else self.here
        name = Path(current).name if current else "session.csv"
        chosen = filedialog.asksaveasfilename(
            parent=self,
            title="Dove salvare il CSV",
            initialdir=initial,
            initialfile=name,
            defaultextension=".csv",
            filetypes=[("CSV", "*.csv"), ("Tutti i file", "*.*")],
        )
        if not chosen:
            return
        self.csv_path.delete(0, "end")
        self.csv_path.insert(0, chosen)

    def describe(self, path: Path) -> str:
        try:
            header, samples = load(path)
        except SystemExit as exc:
            return str(exc)
        count = len(samples)
        odr = header["odr_hz"] or 1
        return (
            f"{odr} Hz · {count} campioni · {count / odr:.2f} s · "
            f"±{header['accel_fs_g']} g · ±{header['gyro_fs_dps']} dps"
        )

    def run_convert(self) -> None:
        source = self.bin_path.get().strip()
        destination = self.csv_path.get().strip()
        if not source:
            self.status.configure(text="Scegli prima il file binario.", fg=DANGER)
            return
        src = Path(source)
        if not src.is_file():
            self.status.configure(text="Quel file binario non c'è.", fg=DANGER)
            return
        if not destination:
            self.pick_csv()
            destination = self.csv_path.get().strip()
            if not destination:
                return
        dest = Path(destination)
        if dest.exists() and not messagebox.askyesno(
            "Sovrascrivere",
            f"Esiste già\n{dest}\n\nLo sostituisco?",
            parent=self,
        ):
            return
        try:
            convert(src, dest)
        except (SystemExit, OSError, ValueError) as exc:
            self.status.configure(text=str(exc) or "Conversione non riuscita.", fg=DANGER)
            return
        self.status.configure(text=f"CSV pronto: {dest}", fg=OK)


def main() -> None:
    Converter().mainloop()


if __name__ == "__main__":
    main()
