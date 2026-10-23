#!/usr/bin/env python3
"""Convert an IceSense Nano 33 session.bin into CSV.

The header matches code/h7/src/session_log.h. Samples are little-endian
int16 ax, ay, az, gx, gy, gz. LSM6DS3 gyro counts are 70 mdps per LSB.
"""

from __future__ import annotations

import argparse
import struct
import sys
import tempfile
from pathlib import Path

HEADER = struct.Struct("<8s7H2B3I4I12s")
SAMPLE = struct.Struct("<6h")
HEADER_BYTES = 64
SAMPLE_BYTES = 12
LSM6_WHOAMI = 0x69
GYRO_MDPS_PER_LSB = 70.0


def load(path: Path) -> tuple[dict, list[tuple[int, int, int, int, int, int]]]:
    blob = path.read_bytes()
    if len(blob) < HEADER_BYTES:
        raise SystemExit(f"{path}: file piu corto dell'header")
    fields = HEADER.unpack_from(blob, 0)
    magic = fields[0]
    if magic != b"ICESLOG1":
        raise SystemExit(f"{path}: magic {magic!r}, atteso ICESLOG1")
    header = {
        "header_bytes": fields[1],
        "sample_bytes": fields[2],
        "odr_hz": fields[3],
        "gyro_fs_dps": fields[4],
        "accel_fs_g": fields[5],
        "gyro_bw_hz": fields[6],
        "accel_bw_hz": fields[7],
        "whoami": fields[8],
        "clean_stop": fields[9],
        "t0_ms": fields[10],
        "sample_count": fields[11],
        "overflow_count": fields[12],
        "holes": [index for index in fields[13:17] if index != 0xFFFFFFFF],
    }
    if header["header_bytes"] != HEADER_BYTES or header["sample_bytes"] != SAMPLE_BYTES:
        raise SystemExit(f"{path}: header inatteso")
    if header["odr_hz"] == 0:
        raise SystemExit(f"{path}: ODR assente")
    body = blob[HEADER_BYTES:]
    usable = len(body) - (len(body) % SAMPLE_BYTES)
    samples = [SAMPLE.unpack_from(body, offset) for offset in range(0, usable, SAMPLE_BYTES)]
    return header, samples


def scales(header: dict) -> tuple[float, float]:
    accel_lsb = 32768.0 / header["accel_fs_g"]
    if header["whoami"] == LSM6_WHOAMI:
        gyro_lsb = 1000.0 / GYRO_MDPS_PER_LSB
    else:
        gyro_lsb = 32768.0 / header["gyro_fs_dps"]
    return accel_lsb, gyro_lsb


def write_csv(path: Path, header: dict, samples: list[tuple[int, ...]], dest) -> None:
    accel_lsb, gyro_lsb = scales(header)
    holes = set(header["holes"])
    dest.write(
        f"# odr_hz={header['odr_hz']} whoami=0x{header['whoami']:02x} "
        f"gyro_bw_hz={header['gyro_bw_hz']} accel_bw_hz={header['accel_bw_hz']} "
        f"overflow_count={header['overflow_count']} recorded_holes={len(header['holes'])} "
        f"clean_stop={header['clean_stop']} t0_ms={header['t0_ms']} source={path.name}\n"
    )
    dest.write("t_s,ax_g,ay_g,az_g,gx_dps,gy_dps,gz_dps,gap\n")
    odr = header["odr_hz"]
    for index, (ax, ay, az, gx, gy, gz) in enumerate(samples):
        gap = 1 if index in holes else 0
        dest.write(
            f"{index / odr:.6f},{ax / accel_lsb:.6f},{ay / accel_lsb:.6f},{az / accel_lsb:.6f},"
            f"{gx / gyro_lsb:.6f},{gy / gyro_lsb:.6f},{gz / gyro_lsb:.6f},{gap}\n"
        )


def convert(src: Path, dest_path: Path | None) -> None:
    header, samples = load(src)
    if dest_path is None:
        write_csv(src, header, samples, sys.stdout)
        return
    with dest_path.open("w", encoding="utf-8", newline="\n") as handle:
        write_csv(src, header, samples, handle)


def self_test() -> None:
    header = HEADER.pack(
        b"ICESLOG1",
        HEADER_BYTES,
        SAMPLE_BYTES,
        416,
        2000,
        16,
        208,
        200,
        LSM6_WHOAMI,
        1,
        50,
        2,
        1,
        1,
        0xFFFFFFFF,
        0xFFFFFFFF,
        0xFFFFFFFF,
        b"\x00" * 12,
    )
    # 2048 LSB is 1 g at ±16 g. 1000 gyro LSB is 70 dps at 70 mdps/LSB.
    samples = SAMPLE.pack(0, 0, 2048, 1000, 0, 0) + SAMPLE.pack(0, 0, 2048, 0, 0, 0)
    with tempfile.TemporaryDirectory() as folder:
        src = Path(folder) / "session.bin"
        src.write_bytes(header + samples)
        loaded, rows = load(src)
        assert loaded["odr_hz"] == 416
        assert loaded["whoami"] == LSM6_WHOAMI
        assert loaded["holes"] == [1]
        accel_lsb, gyro_lsb = scales(loaded)
        assert abs(rows[0][2] / accel_lsb - 1.0) < 1e-6
        assert abs(rows[0][3] / gyro_lsb - 70.0) < 1e-6
        out = Path(folder) / "session.csv"
        convert(src, out)
        text = out.read_text(encoding="utf-8")
        assert "gap" in text.splitlines()[1]
        assert lines_end_ok(text)
        assert "temp" not in text.lower()
    print("self-test ok")


def lines_end_ok(text: str) -> bool:
    lines = [line for line in text.strip().splitlines() if not line.startswith("#")]
    return lines[1].endswith(",0") and lines[2].endswith(",1") and ",70.000000," in lines[1]


def main() -> None:
    parser = argparse.ArgumentParser(description="Converte session.bin di IceSense Nano 33 in CSV")
    parser.add_argument("session", nargs="?", type=Path, help="file session.bin")
    parser.add_argument("-o", "--output", type=Path, help="CSV di destinazione, altrimenti stdout")
    parser.add_argument("--self-test", action="store_true", help="verifica il formato su un file sintetico")
    args = parser.parse_args()
    if args.self_test:
        self_test()
        return
    if args.session is None:
        parser.error("serve session.bin, oppure --self-test")
    convert(args.session, args.output)


if __name__ == "__main__":
    main()
