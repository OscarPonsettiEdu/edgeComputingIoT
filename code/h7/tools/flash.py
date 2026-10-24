#!/usr/bin/env python3
"""Build and flash both Portenta H7 cores.

Asks whether the M4 should simulate the IMU or read the MPU-6886 on D11/D12.
The choice is written to platformio.ini as ICESENSE_SYNTHETIC, then the M4
and the M7 are uploaded. The M7 serves the page and starts the M4.
"""

from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INI = ROOT / "platformio.ini"
FLAG = re.compile(r"(build_flags\s*=\s*-D\s*ICESENSE_SYNTHETIC=)\d+")


def pio_bin() -> str:
    found = shutil.which("pio")
    if found:
        return found
    bundled = Path.home() / ".platformio" / "penv" / "bin" / "pio"
    if bundled.is_file():
        return str(bundled)
    sys.exit("pio not found. Install PlatformIO, then run this again.")


def choose(argv: list[str]) -> bool:
    """Return True when the M4 should simulate the IMU."""
    if len(argv) > 2:
        sys.exit("usage: flash.py [synthetic|imu]")
    if len(argv) == 2:
        name = argv[1].lower()
        if name in ("synthetic", "sintetica", "1"):
            return True
        if name in ("imu", "gyro", "0", "2"):
            return False
        sys.exit("version must be synthetic or imu")

    print("Versione da caricare sulla Portenta:")
    print("  1  sintetica   (senza IMU, FIFO in RAM)")
    print("  2  imu         (MPU-6886 su D11 e D12)")
    entered = input("Scelta [1]: ").strip().lower()
    if entered in ("", "1", "synthetic", "sintetica"):
        return True
    if entered in ("2", "0", "imu", "gyro"):
        return False
    sys.exit("scelta non valida")


def write_flag(synthetic: bool) -> None:
    text = INI.read_text(encoding="utf-8")
    value = "1" if synthetic else "0"
    updated, count = FLAG.subn(rf"\g<1>{value}", text, count=1)
    if count != 1:
        sys.exit(f"{INI} has no ICESENSE_SYNTHETIC build flag")
    INI.write_text(updated, encoding="utf-8")
    label = "sintetica" if synthetic else "imu"
    print(f"ICESENSE_SYNTHETIC={value} ({label})")


def upload(pio: str, env: str) -> None:
    print(f"\n--- {env} ---")
    result = subprocess.run([pio, "run", "-e", env, "-t", "upload"], cwd=ROOT)
    if result.returncode != 0:
        sys.exit(result.returncode)


def main() -> None:
    synthetic = choose(sys.argv)
    write_flag(synthetic)
    pio = pio_bin()
    upload(pio, "portenta_h7_m4")
    upload(pio, "portenta_h7_m7")
    print("\nFatto. Rete IceSense, password icesense, pagina http://192.168.4.1")


if __name__ == "__main__":
    main()
