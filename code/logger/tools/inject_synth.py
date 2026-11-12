#!/usr/bin/env python3
"""Send a known 240-sample IMU sequence over USB after the board starts a log.

Each line is "S ax ay az gx gy gz" in the same int16 units stored in
session.bin: 2048 LSB/g and 16.384 LSB/dps. The body CRC matches zlib.crc32
of those little-endian samples, which the firmware prints on stop.
"""

from __future__ import annotations

import glob
import os
import struct
import time
import zlib

COUNT = 240
SAMPLE = struct.Struct("<6h")


def pattern(index: int) -> tuple[int, int, int, int, int, int]:
    # Still accel at 1 g on Z. Gyro X ramps through about ±220 dps.
    # Gyro Y flips between +10 and -10 dps every 20 samples.
    ax = 0
    ay = 0
    az = 2048
    gx = (index - 120) * 30
    gy = 164 if (index // 20) % 2 == 0 else -164
    gz = 0
    return ax, ay, az, gx, gy, gz


def samples() -> bytes:
    return b"".join(SAMPLE.pack(*pattern(index)) for index in range(COUNT))


def main() -> None:
    body = samples()
    expected = zlib.crc32(body) & 0xFFFFFFFF
    path = "/tmp/icesense-synth-samples.bin"
    with open(path, "wb") as handle:
        handle.write(body)
    print(f"attesi {COUNT} campioni crc={expected:08X} file={path}", flush=True)

    deadline = time.time() + 8
    port = ""
    while time.time() < deadline:
        found = sorted(glob.glob("/dev/cu.usbmodem*"))
        if found:
            port = found[-1]
            break
        time.sleep(0.1)
    if not port:
        raise SystemExit("porta USB assente")
    print(f"porta {port}", flush=True)

    fd = os.open(port, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
    import termios

    attrs = termios.tcgetattr(fd)
    attrs[4] = attrs[5] = termios.B115200
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    print("in ascolto, premi Avvia sul telefono", flush=True)

    text = ""
    started = False
    end = time.time() + 180
    while time.time() < end:
        try:
            chunk = os.read(fd, 4096)
        except BlockingIOError:
            chunk = b""
        except OSError as exc:
            print(f"read_err {exc}", flush=True)
            break
        if chunk:
            text += chunk.decode("utf-8", "replace")
            while "\n" in text:
                line, text = text.split("\n", 1)
                line = line.strip()
                if not line:
                    continue
                print(line, flush=True)
                if not started and line.startswith("start sintetica"):
                    started = True
                    payload = "".join(
                        "S %d %d %d %d %d %d\n" % pattern(index) for index in range(COUNT)
                    ).encode("ascii")
                    sent = 0
                    while sent < len(payload):
                        wrote = os.write(fd, payload[sent : sent + 256])
                        if wrote <= 0:
                            time.sleep(0.01)
                            continue
                        sent += wrote
                        time.sleep(0.01)
                    print(f"inviati {COUNT}", flush=True)
                if started and line.startswith("stop samples="):
                    ok = f"crc={expected:08X}" in line.replace(" ", "").upper() or f"crc={expected:08X}" in line.upper()
                    # Firmware prints HEX without forcing width, so compare the number.
                    marked = line.upper().split("CRC=", 1)
                    got = marked[1].strip() if len(marked) == 2 else ""
                    match = got == f"{expected:08X}" or got == f"{expected:X}"
                    print(
                        f"CONFRONTO {'ok' if match else 'diverso'} atteso={expected:08X} letto={got}",
                        flush=True,
                    )
                    os.close(fd)
                    return
        else:
            time.sleep(0.05)
    print("tempo scaduto, Avvia non visto", flush=True)
    os.close(fd)


if __name__ == "__main__":
    main()
