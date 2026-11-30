#!/usr/bin/env python3
"""Run the firmware tap detector and metrics engine on the real logs, on the computer.

1. Detector. Every three-tap sequence found in every log under log/. The
   reference is the start of log/RealLogs/TestSession1/session3/"session 1-2.bin":
   third tap at 37.14 s, confirmed on video (0:05). Session 1 and 2 have their
   taps at 11.60 s and 34.86 s. The TestSession2 raw logs end on the taps
   that closed the training. Every other log must give nothing.

2. End with the taps, as on the board: a training started by three taps ends
   with three more.
   A. Every real log is one training, with the tap end on. For the three logs
      that open with the taps, the training starts after them. The end must
      never fire: nothing in the skating may pass as three taps.
   B. The same trainings with one of the three real tap sequences appended.
      The end must fire on it, 0.56 s after its third tap, and the report must
      be the same as without it: the taps must not add jumps, spins, falls,
      pauses or strides.

Exit code 1 when a check fails.

  python3 tools/check_taps.py
"""

from __future__ import annotations

import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT.parents[1] / "log"
TAP = ROOT / "lib" / "icesense_tap"
ENGINE = ROOT / "lib" / "icesense_metrics"
RATE = 500
TOLERANCE_S = 0.1
CONFIRM_S = 0.56  # the detector fires this long after the third tap

# Time of the third tap of every sequence, in seconds of the log.
REFERENCE = "RealLogs/TestSession1/session3/session 1-2.bin"
EXPECTED = {
    REFERENCE: [37.14],
    "RealLogs/TestSession1/session1/session1.bin": [11.60],
    "RealLogs/TestSession1/session2/session2.bin": [34.86],
    # The raw logs of the board end on the three taps that closed the training:
    # the board stops writing there, so these are real taps.
    "RealLogs/TestSession2/logs/icesense-32-raw.bin": [224.10],
    "RealLogs/TestSession2/logs/icesense-33-raw.bin": [185.89],
    "RealLogs/TestSession2/logs/icesense-34-raw.bin": [204.17],
    "RealLogs/TestSession2/logs/session 4 granchio.bin": [38.92],
    "RealLogs/TestSession2/logs/session6.bin": [884.19],
}
# The real tap sequences used as the end of a training: log, from, to, third tap (s).
CLIPS = {
    "session1": ("RealLogs/TestSession1/session1/session1.bin", 10.1, 12.3, 11.60),
    "session2": ("RealLogs/TestSession1/session2/session2.bin", 33.0, 35.6, 34.86),
    "session 1-2": (REFERENCE, 35.5, 37.9, 37.14),
}
COUNTS = ("jumps", "spins", "falls", "pauses", "strides")


def compiler() -> str:
    found = shutil.which("c++") or shutil.which("g++") or shutil.which("clang++")
    if not found:
        raise SystemExit("Serve un compilatore C++ (c++, g++ o clang++).")
    return found


def build(workdir: Path) -> tuple[Path, Path]:
    cxx = compiler()
    flags = ["-std=c++17", "-O2", "-Wall", "-Wextra", f"-I{TAP / 'include'}", f"-I{ENGINE / 'include'}"]
    taps = workdir / "tap_check"
    sim = workdir / "training_sim"
    subprocess.run([cxx, *flags, str(ROOT / "tools" / "tap_check.cpp"), str(TAP / "src" / "tap.cpp"), "-o", str(taps)],
                   check=True)
    subprocess.run([cxx, *flags, str(ROOT / "tools" / "training_sim.cpp"), str(TAP / "src" / "tap.cpp"),
                    str(ENGINE / "src" / "engine.cpp"), "-o", str(sim)], check=True)
    return taps, sim


def samples_500(path: Path) -> list[bytes]:
    blob = path.read_bytes()
    stride = struct.unpack_from("<H", blob, 12)[0] // RATE
    body = blob[64:]
    return [body[i * 12 : i * 12 + 12] for i in range(0, len(body) // 12, stride)]


def simulate(sim: Path, workdir: Path, samples: list[bytes], wait: bool) -> dict:
    raw = workdir / "case.raw"
    raw.write_bytes(b"".join(samples))
    out = subprocess.run([str(sim), str(raw), "1" if wait else "0", "1"], check=True, capture_output=True,
                         text=True).stdout
    result: dict = {"events": []}
    for line in out.splitlines():
        word, *rest = line.split(" ")
        if word in ("START", "END", "EOF"):
            result[word] = int(rest[0])
        elif word == "EV":
            result["events"].append((rest[0], rest[1]))
        elif word == "COUNTS":
            result["counts"] = dict(item.split("=") for item in rest)
    return result


def check_detector(taps: Path, logs: list[Path]) -> int:
    print("1. Rilevatore: ogni sequenza di 3 tap in ogni log\n")
    out = subprocess.run([str(taps), *map(str, logs)], check=True, capture_output=True, text=True).stdout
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
    return failed


def check_end(sim: Path, workdir: Path, logs: list[Path]) -> int:
    print("\n2. Fine allenamento con i tap\n")
    clips = {}
    for label, (rel, start, stop, third) in CLIPS.items():
        clips[label] = (samples_500(LOGS / rel)[int(start * RATE) : int(stop * RATE)], third - start)
    failed = 0
    for path in logs:
        rel = path.relative_to(LOGS).as_posix()
        if not rel.startswith("RealLogs/TestSession1/"):
            continue
        samples = samples_500(path)
        wait = rel in EXPECTED
        base = simulate(sim, workdir, samples, wait)
        start = f"parte a {base['START'] / RATE:.2f} s, " if wait else ""
        ok_a = "END" not in base
        failed += not ok_a
        what = "nessuna fine falsa" if ok_a else f"FINE FALSA a {base['END'] / RATE:.2f} s"
        print(f"  {'ok' if ok_a else 'NO'}  A {rel}: {start}{what}")
        for label, (clip, third) in clips.items():
            run = simulate(sim, workdir, samples + clip, wait)
            expected_end = len(samples) + (third + CONFIRM_S) * RATE
            end_ok = "END" in run and abs(run["END"] - expected_end) <= TOLERANCE_S * RATE
            diff = {k: (base["counts"][k], run["counts"][k]) for k in COUNTS if base["counts"][k] != run["counts"][k]}
            new_events = [e for e in run["events"] if e not in base["events"]]
            ok_b = end_ok and not diff and not new_events
            failed += not ok_b
            if ok_b:
                note = "fine sui tap, report uguale"
            else:
                parts = []
                if not end_ok:
                    parts.append("fine non sui tap" if "END" in run else "nessuna fine")
                if diff:
                    parts.append("conteggi " + ", ".join(f"{k} {a}->{b}" for k, (a, b) in diff.items()))
                if new_events:
                    parts.append("eventi in più " + ", ".join(f"{k} {t} s" for k, t in new_events))
                note = "; ".join(parts)
            print(f"  {'ok' if ok_b else 'NO'}     B + tap {label}: {note}")
    return failed


def main() -> int:
    logs = sorted(LOGS.rglob("*.bin"))
    if not any(path.relative_to(LOGS).as_posix() == REFERENCE for path in logs):
        raise SystemExit(f"Manca il log di riferimento {REFERENCE}.")
    with tempfile.TemporaryDirectory() as tmp:
        workdir = Path(tmp)
        taps, sim = build(workdir)
        failed = check_detector(taps, logs)
        failed += check_end(sim, workdir, logs)
    print("\nTutto come atteso." if not failed else f"\n{failed} controlli diversi dall'atteso.")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
