#!/usr/bin/env python3
"""Send a 500 Hz session to a Portenta running the USB firmware.

The metrics run on the board. This script only writes samples to the USB
port and, with --check, compares the report the board prints.
"""

from __future__ import annotations

import argparse
import json
import struct
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
GOLDEN = ROOT / "test" / "golden" / "session3.json"
SAMPLE = struct.Struct("<6h")


def load_bin(path: Path) -> list[tuple[int, int, int, int, int, int]]:
    blob = path.read_bytes()
    if blob[:8] != b"ICESLOG1":
        raise SystemExit(f"{path} is not an ICESLOG1 file")
    odr = struct.unpack_from("<H", blob, 12)[0]
    stride = 2 if odr == 1000 else 1
    if odr not in (500, 1000):
        raise SystemExit(f"unsupported rate {odr}")
    body = blob[64:]
    count = len(body) // 12
    samples = []
    for index in range(0, count, stride):
        samples.append(SAMPLE.unpack_from(body, index * 12))
    return samples


def frame(samples: list[tuple[int, ...]]) -> bytes:
    chunks = [b"ICESUSB\n"]
    step = 250
    for offset in range(0, len(samples), step):
        block = samples[offset : offset + step]
        chunks.append(b"S" + struct.pack("<H", len(block)))
        chunks.append(b"".join(SAMPLE.pack(*sample) for sample in block))
    chunks.append(b"E")
    return b"".join(chunks)


def read_report(port, timeout: float) -> str:
    text = ""
    deadline = time.time() + timeout
    while time.time() < deadline:
        waiting = port.in_waiting if hasattr(port, "in_waiting") else 0
        chunk = port.read(waiting or 1)
        if chunk:
            text += chunk.decode("utf-8", "replace")
            if "\nEND\n" in text or text.rstrip().endswith("END"):
                break
        else:
            time.sleep(0.05)
    start = text.find("REPORT\n")
    end = text.find("\nEND", start if start >= 0 else 0)
    if start < 0 or end < 0:
        raise SystemExit("the board did not return a report")
    return text[start + len("REPORT\n") : end]


def main() -> None:
    parser = argparse.ArgumentParser(description="Replay a session into the IceSense USB firmware")
    parser.add_argument("bin", type=Path)
    parser.add_argument("--port", default="")
    parser.add_argument("--check", action="store_true", help="compare jump and spin counts with the golden")
    args = parser.parse_args()
    samples = load_bin(args.bin)
    payload = frame(samples)
    try:
        import serial
    except ImportError as exc:
        raise SystemExit("pyserial is required on the machine that talks to the board") from exc
    port_name = args.port
    if not port_name:
        from glob import glob

        found = sorted(glob("/dev/cu.usbmodem*"))
        if not found:
            raise SystemExit("no Portenta USB port")
        port_name = found[-1]
    with serial.Serial(port_name, 115200, timeout=0.2) as port:
        print(f"send {len(samples)} samples to {port_name}", flush=True)
        view = memoryview(payload)
        sent = 0
        while sent < len(view):
            wrote = port.write(view[sent : sent + 1024])
            if not wrote:
                time.sleep(0.01)
                continue
            sent += wrote
        report = json.loads(read_report(port, max(30.0, len(samples) / 500 + 15)))
    print(
        f"jumps={len(report.get('jumps', []))} spins={len(report.get('spins', []))} "
        f"active={report.get('active_s')}",
        flush=True,
    )
    if not args.check:
        return
    golden = json.loads(GOLDEN.read_text())
    key = args.bin.stem.split()[0]
    if key not in golden:
        print(f"no golden entry for {key}")
        return
    expected = golden[key]
    if len(report.get("jumps", [])) != len(expected["jumps"]) or len(report.get("spins", [])) != len(expected["spins"]):
        raise SystemExit("report does not match the golden counts")
    print("matches golden counts")


if __name__ == "__main__":
    main()
