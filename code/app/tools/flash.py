#!/usr/bin/env python3
"""Build and flash both Portenta cores.

This is for a connected board. Development does not run it.

  flash.py imu
  flash.py usb
  flash.py imu raw

`raw` sets ICESENSE_RAW_LOG for that build, then restores platformio.ini.
"""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INI = ROOT / "platformio.ini"
FLAG = re.compile(r"(ICESENSE_RAW_LOG=)\d+")


def pio_bin() -> str:
    found = shutil.which("pio")
    if found:
        return found
    bundled = Path.home() / ".platformio" / "penv" / "bin" / "pio"
    if bundled.is_file():
        return str(bundled)
    sys.exit("pio not found")


def choose(argv: list[str]) -> tuple[str, bool]:
    if len(argv) < 2 or len(argv) > 3:
        sys.exit("usage: flash.py imu|usb [raw]")
    source = argv[1].lower()
    if source not in ("imu", "usb"):
        sys.exit("source must be imu or usb")
    raw = len(argv) == 3 and argv[2].lower() == "raw"
    if len(argv) == 3 and not raw:
        sys.exit("the only extra flag is raw")
    return source, raw


def upload(pio: str, env: str) -> None:
    print(f"\n--- {env} ---")
    result = subprocess.run([pio, "run", "-e", env, "-t", "upload"], cwd=ROOT)
    if result.returncode != 0:
        sys.exit(result.returncode)


def main() -> None:
    source, raw = choose(sys.argv)
    original = INI.read_text(encoding="utf-8")
    if raw:
        updated, count = FLAG.subn(r"\g<1>1", original)
        if count < 1:
            sys.exit(f"{INI} has no ICESENSE_RAW_LOG flag")
        INI.write_text(updated, encoding="utf-8")
        print(f"ICESENSE_RAW_LOG=1 for this flash ({count} flags)")
    pio = pio_bin()
    suffix = "_usb" if source == "usb" else ""
    try:
        upload(pio, f"portenta_h7_m4{suffix}")
        upload(pio, f"portenta_h7_m7{suffix}")
    finally:
        if raw:
            INI.write_text(original, encoding="utf-8")
    print("\nDone. Network IceSense, password icesense, page http://192.168.4.1")
    if source == "usb":
        print("Then: python3 tools/replay_usb.py <session.bin>")


if __name__ == "__main__":
    main()
