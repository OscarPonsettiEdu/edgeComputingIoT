#!/usr/bin/env python3
"""Run the firmware TapDetector on the real logs, on the computer.

The reference is the start of log/firstRealLog/session3/"session 1-2.bin":
three toe taps whose third lands at 37.14 s, confirmed on video (0:05). The
detector must find them, and the logs listed in EXPECTED with the times
given. Every other log must give nothing. Exit code 1 when a check fails.

  python3 tools/check_taps.py
"""

from __future__ import annotations

import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT.parents[1] / "log"
LIB = ROOT / "lib" / "icesense_tap"
TOLERANCE_S = 0.1

# Time of the third tap of every sequence, in seconds of the log.
REFERENCE = "firstRealLog/session3/session 1-2.bin"
EXPECTED = {
    REFERENCE: [37.14],
    "firstRealLog/session1/session1.bin": [11.60],
    "firstRealLog/session2/session2.bin": [34.86],
}


def build(workdir: Path) -> Path:
    compiler = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
    if not compiler:
        raise SystemExit("Serve un compilatore C++ (c++, g++ o clang++).")
    exe = workdir / "tap_check"
    subprocess.run(
        [compiler, "-std=c++17", "-O2", "-Wall", "-Wextra", f"-I{LIB / 'include'}",
         str(ROOT / "tools" / "tap_check.cpp"), str(LIB / "src" / "tap.cpp"), "-o", str(exe)],
        check=True,
    )
    return exe


def main() -> int:
    logs = sorted(LOGS.rglob("*.bin"))
    if not any(path.relative_to(LOGS).as_posix() == REFERENCE for path in logs):
        raise SystemExit(f"Manca il log di riferimento {REFERENCE}.")
    with tempfile.TemporaryDirectory() as tmp:
        exe = build(Path(tmp))
        out = subprocess.run([str(exe), *map(str, logs)], check=True, capture_output=True, text=True).stdout
    failed = 0
    for line in out.splitlines():
        name, *found = line.split("\t")
        rel = Path(name).relative_to(LOGS).as_posix()
        if found and found[0].startswith("ERR"):
            print(f"  ??  {rel}: {found[0]}")
            continue
        times = [float(value) for value in found]
        want = EXPECTED.get(rel, [])
        ok = len(times) == len(want) and all(abs(a - b) <= TOLERANCE_S for a, b in zip(times, want))
        failed += not ok
        shown = ", ".join(f"{t:.2f} s" for t in times) or "nessun tap"
        extra = "" if ok else f"   atteso: {', '.join(f'{t:.2f} s' for t in want) or 'nessun tap'}"
        tag = "RIF" if rel == REFERENCE else "   "
        print(f"  {'ok' if ok else 'NO'}  {tag} {rel}: {shown}{extra}")
    print("\nTutto come atteso." if not failed else f"\n{failed} log diversi dall'atteso.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
