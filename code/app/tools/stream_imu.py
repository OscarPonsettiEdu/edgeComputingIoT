#!/usr/bin/env python3
"""Play a log to the USB build as if it were the sensor, nothing more.

It does not start the training. As on the ice, Start training on the phone
does: the board waits for the three toe taps, and the metrics start half a
second after the third. This script waits for that Start, then sends the
samples in real time. Three more toe taps in the log end the training, as
on the ice: the board sends the report and the script stops sending. If the
log ends first, the stream stays open, like a sensor that is still on, until
Stop training on the phone closes the report. Then it prints the report.

  python3 tools/stream_imu.py                     (asks for the log)
  python3 tools/stream_imu.py "log/RealLogs/TestSession1/session3/session 1-2.bin"
  python3 tools/stream_imu.py <file> --from 35      (starts the log at 35 s)
  python3 tools/stream_imu.py <file> --tap-end   (appends three real toe taps to end it)
  python3 tools/stream_imu.py <file> --close      (closes the report at the end of the log)

On the ice the skater taps a moment after Start. --from skips the part of the
log before that: for session3/"session 1-2.bin" use --from 35, so the taps at
36.1-37.1 s arrive about a second after Start (the detector wants half a
second of log before the first tap).

No log has taps at the end. --tap-end appends the real taps of
session3/"session 1-2.bin" (35.5-37.9 s: calm, three taps, calm) after the
log, so the end by taps can be tried on any log.

For the logs without taps use inject_real_data.py, which starts the training
itself at the first sample.
"""

from __future__ import annotations

import struct
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

from inject_real_data import (  # noqa: E402
    LOGS,
    SAMPLE,
    ask_files,
    folders,
    load_bin,
    open_port,
    port_name,
    show_report,
    show_upload,
    write_all,
)

RATE_HZ = 500
# Real toe taps to append with --tap-end: half a second of calm, the three
# taps of the reference log (36.1-37.1 s), then calm.
TAP_LOG = LOGS / "RealLogs" / "TestSession1" / "session3" / "session 1-2.bin"
TAP_FROM_S = 35.5
TAP_TO_S = 37.9


def board_idle(port) -> bool:
    """True when the board is outside a training and answers ICESGET.

    Inside a training the board only listens for the sample stream, which
    ignores these bytes, so no answer means it is already waiting for data.
    """
    port.reset_input_buffer()
    write_all(port, b"ICESGET\n")
    text = ""
    deadline = time.time() + 2.0
    while time.time() < deadline:
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            text += chunk.decode("utf-8", "replace")
    port.reset_input_buffer()
    return "FLASH " in text


def close_open_training(port) -> None:
    """Ends a training left open, for example by a stream stopped halfway.

    The zeros finish a half block, ICESUSB covers a stream that never began,
    and E closes it. The board prints the report, which is skipped.
    """
    write_all(port, bytes(3100) + b"ICESUSB\nE")
    wait_report(port, 10)
    port.reset_input_buffer()


def wait_for_start(port) -> None:
    print("Press Start training on the phone. Waiting...", flush=True)
    text = ""
    while True:
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            text = (text + chunk.decode("utf-8", "replace"))[-64:]
            if "TRAINING\n" in text:
                print("Start received: the board waits for the 3 taps.", flush=True)
                return


def stream(port, samples: list[tuple[int, ...]], label: str) -> str:
    """Sends the samples in real time. Stops early when the board starts
    sending the report, because three toe taps ended the training; returns
    what it has read of it."""
    write_all(port, b"ICESUSB\n")
    total = len(samples)
    sent = 0
    started = time.perf_counter()
    shown = -1
    heard = ""
    while sent < total:
        if port.in_waiting:
            heard += port.read(port.in_waiting).decode("utf-8", "replace")
            if "REPORT\n" in heard:
                print(f"\nThree end taps at {sent / RATE_HZ:.1f} s of the stream: the board closed the training.",
                      flush=True)
                return heard[heard.index("REPORT\n") :]
        block = samples[sent : sent + 250]
        write_all(port, b"S" + struct.pack("<H", len(block)) + b"".join(SAMPLE.pack(*s) for s in block))
        sent += len(block)
        wait = started + sent / RATE_HZ - time.perf_counter()
        if wait > 0:
            time.sleep(wait)
        second = int(sent / RATE_HZ)
        if second != shown:
            shown = second
            show_upload(label, sent, total, started)
            print(flush=True)
    return ""


def wait_report(port, timeout: float | None = None, text: str = "") -> str:
    deadline = None if timeout is None else time.time() + timeout
    while "\nEND\n" not in text and (deadline is None or time.time() < deadline):
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            text += chunk.decode("utf-8", "replace")
    start = text.find("REPORT\n")
    end = text.find("\nEND", start if start >= 0 else 0)
    return text[start + len("REPORT\n") : end] if start >= 0 and end >= 0 else ""


def main() -> None:
    argv = sys.argv[1:]
    close = "--close" in argv
    tap_end = "--tap-end" in argv
    skip = 0.0
    if "--from" in argv:
        at = argv.index("--from")
        try:
            skip = float(argv[at + 1])
        except (IndexError, ValueError):
            raise SystemExit("--from wants seconds, for example --from 35")
        del argv[at : at + 2]
    args = [a for a in argv if a not in ("--close", "--tap-end")]
    if args:
        path = Path(args[0]).expanduser().resolve()
        if not path.exists():
            raise SystemExit(f"Cannot find {path}")
    else:
        rows = folders()
        if not rows:
            raise SystemExit(f"No .bin in {LOGS}.")
        path = ask_files(rows)[0]
    samples = load_bin(path)[int(skip * RATE_HZ) :]
    if not samples:
        raise SystemExit(f"The log is shorter than {skip:.0f} s.")
    log_s = len(samples) / RATE_HZ
    if tap_end:
        samples += load_bin(TAP_LOG)[int(TAP_FROM_S * RATE_HZ) : int(TAP_TO_S * RATE_HZ)]
    name = port_name()
    print(f"Port {name}. Log {path.name} from {skip:.1f} s, {log_s:.0f} s to send.")
    if tap_end:
        print(f"Appended the 3 real taps of {TAP_LOG.name}: they arrive at {log_s + 0.6:.1f}-{log_s + 1.6:.1f} s of the stream.")
    with open_port(name) as port:
        if not board_idle(port):
            # A training is already open and its stream may be halfway, so it
            # cannot take a new one: close it and wait for a fresh Start.
            print("The board was still in a training: closing it.", flush=True)
            close_open_training(port)
        wait_for_start(port)
        heard = stream(port, samples, path.name)
        if not heard:
            # Taps in the last block close the training just after it was sent.
            deadline = time.time() + 1.5
            while time.time() < deadline and "REPORT\n" not in heard:
                heard += port.read(port.in_waiting or 1).decode("utf-8", "replace")
            if "REPORT\n" in heard:
                heard = heard[heard.index("REPORT\n") :]
                print("\nThree end taps at the end of the stream: the board closed the training.", flush=True)
            else:
                heard = ""
        if heard:
            report = wait_report(port, None, heard)
        else:
            if close:
                write_all(port, b"E")
                print("End of the log: report closed by the script.", flush=True)
            else:
                print("End of the log. The stream stays open: three taps or Stop training on the phone close the report.",
                      flush=True)
            report = wait_report(port)
    show_report(report, path)


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nInterrupted.")
