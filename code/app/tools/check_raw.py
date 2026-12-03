#!/usr/bin/env python3
"""Check a raw log downloaded from the board (firmware flashed with raw).

1. Header. ICESLOG1, 64 bytes, 12-byte samples at 500 Hz, closed cleanly, no
   M4 overflow, and as many samples as the file holds.
2. With --source, the samples must be the log that was sent to the board,
   byte for byte. inject_real_data.py starts at the first sample of the log;
   stream_imu.py starts after the three toe taps: the start is found in the
   log. A log at 1000 Hz is taken one sample in two, as the sender does.

Without a file it downloads /raw from the board first, and the report too,
into tools/raw/. The computer must be on the IceSense Wi-Fi.

  python3 tools/check_raw.py --source "log/RealLogs/TestSession1/session3/session7.bin"
  python3 tools/check_raw.py icesense-3-raw.bin --source ...
  python3 tools/check_raw.py icesense-3-raw.bin          header only (the ice)

Exit code 1 when a check fails.
"""

from __future__ import annotations

import argparse
import re
import struct
import sys
import time
import urllib.request
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from inject_real_data import LOGS, ROOT, SAMPLE, load_bin  # noqa: E402

OUT = ROOT / "tools" / "raw"
HEADER = struct.Struct("<8sHHHHHHHBBIII4I12s")
RATE = 500


def fetch(board: str, path: str) -> tuple[Path, float]:
    url = (board if board.startswith("http") else "http://" + board) + path
    started = time.perf_counter()
    with urllib.request.urlopen(url, timeout=30) as res:
        body = res.read()
        disposition = res.headers.get("Content-Disposition", "")
    seconds = time.perf_counter() - started
    found = re.search(r'filename="([^"]+)"', disposition)
    name = found.group(1) if found else Path(path).name or "download"
    OUT.mkdir(parents=True, exist_ok=True)
    dest = OUT / name
    dest.write_bytes(body)
    print(f"Downloaded {dest.relative_to(ROOT)}: {len(body)} bytes in {seconds:.1f} s "
          f"({len(body) / 1024 / max(seconds, 1e-3):.0f} KB/s)")
    return dest, seconds


def check_header(blob: bytes) -> tuple[list[str], int]:
    problems = []
    if len(blob) < 64:
        return [f"file of {len(blob)} bytes, the header is missing"], 0
    (magic, header_bytes, sample_bytes, odr, gyro_fs, accel_fs, gyro_bw, accel_bw, whoami, clean,
     t0, count, overflow, *rest) = HEADER.unpack_from(blob, 0)
    body = len(blob) - 64
    print(f"Header: odr {odr} Hz, gyro {gyro_fs} dps, accel {accel_fs} g, whoami 0x{whoami:02X}, "
          f"clean_stop {clean}, samples {count}, overflow {overflow}")
    if magic != b"ICESLOG1":
        problems.append(f"magic {magic!r} instead of ICESLOG1")
    if header_bytes != 64 or sample_bytes != 12:
        problems.append(f"header {header_bytes} and sample {sample_bytes} bytes instead of 64 and 12")
    if odr != RATE:
        problems.append(f"rate {odr} Hz instead of {RATE}")
    if clean != 1:
        problems.append("clean_stop 0: the log was not closed (board switched off or write error)")
    if overflow != 0:
        problems.append(f"{overflow} M4 overflows: samples are missing")
    if body % 12 != 0:
        problems.append(f"{body % 12} extra bytes after the last sample")
    if count != body // 12:
        problems.append(f"the header says {count} samples, the file has {body // 12}")
    return problems, body // 12


def check_source(blob: bytes, source: Path) -> list[str]:
    sent = b"".join(SAMPLE.pack(*sample) for sample in load_bin(source))
    got = blob[64:]
    if not got:
        return ["the raw log has no samples"]
    probe = got[: 12 * 250]
    start = -1
    at = sent.find(probe)
    while at >= 0:
        if at % 12 == 0:
            start = at
            break
        at = sent.find(probe, at + 1)
    if start < 0:
        return [f"the first samples are not in {source.name}: it is not the log sent"]
    n = len(got) // 12
    print(f"Starts at sample {start // 12} of {source.name} ({start / 12 / RATE:.2f} s), "
          f"{n} samples ({n / RATE:.1f} s)")
    expected = sent[start : start + len(got)]
    if got == expected:
        return []
    if len(expected) < len(got):
        return [f"the raw log has {(len(got) - len(expected)) // 12} samples past the end of {source.name}"]
    first = next(i for i in range(0, len(got), 12) if got[i : i + 12] != expected[i : i + 12])
    wrong = sum(1 for i in range(0, len(got), 12) if got[i : i + 12] != expected[i : i + 12])
    return [f"{wrong} samples differ, the first at {first // 12} ({first / 12 / RATE:.2f} s from the start)"]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("file", nargs="?", help="downloaded raw log; without it, the script downloads it from the board")
    parser.add_argument("--source", help="the log sent to the board, for the byte-by-byte comparison")
    parser.add_argument("--board", default="192.168.4.1", help="address of the board")
    args = parser.parse_args()
    if args.file:
        path = Path(args.file)
    else:
        path, _ = fetch(args.board, "/raw")
        fetch(args.board, "/report.json")
    blob = path.read_bytes()
    problems, _ = check_header(blob)
    if args.source:
        source = Path(args.source)
        if not source.is_file():
            source = LOGS / args.source
        problems += check_source(blob, source)
    if problems:
        for problem in problems:
            print(f"  FAIL  {problem}")
        return 1
    print("All as expected.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
