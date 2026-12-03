#!/usr/bin/env python3
"""Send logs to the Portenta, or flash it.

With no arguments it asks for a folder under log/, then a file.
0 sends every file in that folder, in order. Each file starts its own
training on the board over USB, so the page is not needed.

  python3 tools/inject_real_data.py
  python3 tools/inject_real_data.py flash usb [raw] [wifi-off]
  python3 tools/inject_real_data.py flash imu [raw] [wifi-off]
  python3 tools/inject_real_data.py build usb|imu [raw] [wifi-off]   (compile only)
  python3 tools/inject_real_data.py report [file]

raw flashes a firmware that also keeps the raw log: every 500 Hz sample the
engine gets, the same session.bin as code/logger, on the HITL build (usb) as
on the ice (imu). The page then has two downloads, the report and the raw log.
tools/check_raw.py checks a downloaded raw log against the log sent.

wifi-off flashes the product cycle (ICESENSE_LIVE=0), in both builds: Start on
the page turns the Wi-Fi off, the training runs with the radio off, and the
end (three toe taps, or E from this script) turns it back on with the results.
Without it the Wi-Fi stays on and the page follows the training live.
"""

from __future__ import annotations

import json
import re
import shutil
import struct
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
LOGS = ROOT.parents[1] / "log"
INI = ROOT / "platformio.ini"
GOLDEN = ROOT / "tools" / "session3.json"
REPORTS = ROOT / "tools" / "reports"
SAMPLE = struct.Struct("<6h")
RAW_FLAG = re.compile(r"(ICESENSE_RAW_LOG=)\d+")
LIVE_FLAG = re.compile(r"(ICESENSE_LIVE=)\d+")


def load_bin(path: Path) -> list[tuple[int, int, int, int, int, int]]:
    blob = path.read_bytes()
    if blob[:8] != b"ICESLOG1":
        raise SystemExit(f"{path.name} is not an ICESLOG1 file")
    odr = struct.unpack_from("<H", blob, 12)[0]
    if odr not in (500, 1000):
        raise SystemExit(f"{path.name}: rate {odr} Hz not supported")
    stride = 2 if odr == 1000 else 1
    body = blob[64:]
    count = len(body) // 12
    return [SAMPLE.unpack_from(body, index * 12) for index in range(0, count, stride)]


def order_key(path: Path) -> tuple[int, str]:
    numbers = re.findall(r"\d+", path.name)
    return (int(numbers[0]) if numbers else 10**9, path.name)


def folders() -> list[tuple[Path, list[Path]]]:
    found: dict[Path, list[Path]] = {}
    for path in LOGS.rglob("*.bin"):
        found.setdefault(path.parent, []).append(path)
    return [(folder, sorted(found[folder], key=order_key)) for folder in sorted(found)]


def choose(prompt: str, count: int) -> int:
    while True:
        entered = input(prompt).strip()
        if entered.isdigit() and 1 <= int(entered) <= count:
            return int(entered)
        print(f"Type a number from 1 to {count}.")


def ask_files(rows: list[tuple[Path, list[Path]]]) -> list[Path]:
    print("Folder:\n")
    for index, (folder, files) in enumerate(rows, start=1):
        print(f"  {index:2d}  {folder.relative_to(LOGS)}  ({len(files)} file)")
    print()
    folder, files = rows[choose("Number: ", len(rows)) - 1]
    print(f"\nFile in {folder.relative_to(LOGS)}:\n")
    print("   0  all, in order")
    for index, path in enumerate(files, start=1):
        seconds = len(load_bin(path)) / 500.0
        print(f"  {index:2d}  {path.name:40}  {seconds:5.0f} s")
    print()
    while True:
        entered = input("Number: ").strip()
        if entered == "0":
            return files
        if entered.isdigit() and 1 <= int(entered) <= len(files):
            return [files[int(entered) - 1]]
        print(f"0 for all, or 1 to {len(files)}.")


def port_name() -> str:
    from glob import glob

    found = sorted(glob("/dev/cu.usbmodem*"))
    if not found:
        raise SystemExit("No Portenta on USB.")
    return found[-1]


BAR_WIDTH = 30


def show_upload(label: str, sent: int, total: int, started: float) -> None:
    ratio = 1.0 if total == 0 else sent / total
    filled = min(BAR_WIDTH, round(BAR_WIDTH * ratio))
    bar = "█" * filled + "░" * (BAR_WIDTH - filled)
    stats = f"{bar} {ratio * 100:5.1f}%  {sent / 500:6.1f} / {total / 500:.1f} s"
    lag = time.perf_counter() - started - sent / 500.0
    if sent and lag > 1.0:
        stats += f"  ritardo {lag:.1f} s"
    columns = max(40, shutil.get_terminal_size((80, 24)).columns) - 1
    room = columns - len(stats) - 1
    if room < 8:
        text = stats[:columns]
    else:
        name = label if len(label) <= room else label[: room - 1] + "…"
        text = f"{name} {stats}"
    print(f"\r{text}\033[K", end="", flush=True)


def open_port(name: str):
    import serial

    # The Portenta delivers USB bytes only while DTR is on. 1200 baud is what
    # resets it into the bootloader, so this open stays at 115200.
    port = serial.Serial()
    port.port = name
    port.baudrate = 115200
    port.timeout = 0.2
    port.dtr = True
    port.rts = False
    port.open()
    port.dtr = True
    time.sleep(0.1)
    return port


def write_all(port, payload: bytes) -> None:
    view = memoryview(payload)
    sent = 0
    while sent < len(view):
        wrote = port.write(view[sent : sent + 64])
        if not wrote:
            time.sleep(0.01)
            continue
        sent += wrote


def request_training(port, timeout: float = 10.0) -> bool:
    port.reset_input_buffer()
    write_all(port, b"ICESNEW\n")
    text = ""
    deadline = time.time() + timeout
    while time.time() < deadline:
        chunk = port.read(port.in_waiting or 1)
        if chunk:
            text += chunk.decode("utf-8", "replace")
            if "TRAINING\n" in text:
                return True
    return False


def start_training(port) -> None:
    """Starts a new training on the board at the first sample of the log.

    Most logs have no toe taps, so this does not wait for them. To test the
    taps as on the ice, use tools/stream_imu.py and Start on the page.
    """
    if request_training(port):
        return
    # No answer: the board is still inside a training, for example after a
    # send stopped with Ctrl-C or Start pressed on the page. The zeros finish
    # any half block (at most 250 samples of 12 bytes), ICESUSB covers a stream
    # that never began, and E closes it. Then ask again.
    print("The board was still in a training. Closing it and starting again.", flush=True)
    write_all(port, bytes(3100) + b"ICESUSB\nE")
    read_report(port, 5)
    if not request_training(port):
        raise SystemExit("The board did not confirm the training start over USB.")


def send_samples(port, samples: list[tuple[int, ...]], label: str) -> None:
    port.reset_input_buffer()
    write_all(port, b"ICESUSB\n")
    total = len(samples)
    sent = 0
    started = time.perf_counter()
    shown = -1
    show_upload(label, sent, total, started)
    while sent < total:
        block = samples[sent : sent + 250]
        write_all(port, b"S" + struct.pack("<H", len(block)))
        write_all(port, b"".join(SAMPLE.pack(*sample) for sample in block))
        sent += len(block)
        wait = started + sent / 500.0 - time.perf_counter()
        if wait > 0:
            time.sleep(wait)
        show_upload(label, sent, total, started)
        second = int(sent / 500)
        if second != shown:
            shown = second
            print(flush=True)
            show_upload(label, sent, total, started)
    write_all(port, b"E")
    print("\nSending done.", flush=True)


def read_report(port, timeout: float) -> str:
    text = ""
    deadline = time.time() + timeout
    while time.time() < deadline:
        waiting = port.in_waiting or 0
        chunk = port.read(waiting or 1)
        if chunk:
            text += chunk.decode("utf-8", "replace")
            if "\nEND\n" in text:
                break
        else:
            time.sleep(0.05)
    start = text.find("REPORT\n")
    end = text.find("\nEND", start if start >= 0 else 0)
    if start < 0 or end < 0:
        return ""
    return text[start + len("REPORT\n") : end]


def golden_key(path: Path, table: dict) -> str | None:
    compact = re.sub(r"[^0-9a-z\-]", "", path.stem.lower().replace("session", ""))
    for key in sorted(table, key=len, reverse=True):
        if key in compact:
            return key
    return None


def report_path(source: Path) -> Path:
    try:
        relative = source.relative_to(LOGS)
    except ValueError:
        relative = Path(source.name)
    return REPORTS / relative.with_suffix(".json")


def show_report(raw: str, path: Path) -> None:
    if not raw:
        print("The board did not answer over USB. Look at the page.")
        return
    report = json.loads(raw)
    jumps = report.get("jumps", [])
    spins = report.get("spins", [])
    falls = report.get("falls", [])
    pauses = report.get("pauses", [])
    print(
        f"Report: jumps={len(jumps)} spins={len(spins)} falls={len(falls)} "
        f"pauses={len(pauses)} active={report.get('active_s')} s still={report.get('still_s')} s"
    )
    for jump in jumps:
        if jump.get("case") == "A":
            height = f"{jump.get('height_cm', 0):.0f} cm" if jump.get("height_ok") else "height out of range"
            what = f"flight {jump.get('flight_s', 0):.2f} s  {height}"
        else:
            what = f"skate in the air {jump.get('skate_air_s', 0):.2f} s, flight not measurable"
        print(f"  {jump.get('t', 0):5.1f} s  case {jump.get('case', '?')}  {what}")
    for fall in falls:
        print(f"  {fall.get('t', 0):5.1f} s  fall")
    for pause in pauses:
        print(f"  {pause.get('t', 0):5.1f} s  pause of {pause.get('dur', 0):.0f} s")
    dest = report_path(path)
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_text(json.dumps(report, indent=2) + "\n", encoding="utf-8")
    print(f"Saved {dest.relative_to(ROOT)}")
    if not GOLDEN.is_file():
        return
    table = json.loads(GOLDEN.read_text())
    key = golden_key(path, table)
    if key is None:
        return
    expected = table[key]
    cases = [jump.get("case") for jump in jumps]
    same = (
        cases == [jump["case"] for jump in expected["jumps"]]
        and len(spins) == len(expected["spins"])
        and len(falls) == len(expected.get("falls", []))
        and ("pauses" not in expected or len(pauses) == len(expected["pauses"]))
    )
    if same:
        print("Matches session3.json.")
    else:
        want = "".join(jump["case"] for jump in expected["jumps"]) or "-"
        print(
            f"Does not match session3.json: jumps {''.join(cases) or '-'} instead of {want}, "
            f"spins {len(spins)} instead of {len(expected['spins'])}, "
            f"falls {len(falls)} instead of {len(expected.get('falls', []))}"
            + (f", pauses {len(pauses)} instead of {len(expected['pauses'])}." if "pauses" in expected else ".")
        )


def command_send() -> None:
    try:
        import serial  # noqa: F401
    except ImportError as exc:
        raise SystemExit("pyserial is missing: pip3 install pyserial") from exc
    rows = folders()
    if not rows:
        raise SystemExit(f"No .bin in {LOGS}.")
    files = ask_files(rows)
    name = port_name()
    print(f"\nPort {name}.")
    print("The training is started from here, the page is not needed.")
    print("The LED breathes red (USB build). It blinks fast while data arrives.\n")
    with open_port(name) as port:
        count = len(files)
        for index, path in enumerate(files, start=1):
            start_training(port)
            print(f"Sending {path.name}")
            send_samples(port, load_bin(path), f"[{index}/{count}] {path.name}")
            show_report(read_report(port, 20), path)
            print()


def pio_bin() -> str:
    found = shutil.which("pio")
    if found:
        return found
    bundled = Path.home() / ".platformio" / "penv" / "bin" / "pio"
    if bundled.is_file():
        return str(bundled)
    raise SystemExit("pio not found")


def command_flash(source: str, raw: bool, wifi_off: bool, upload: bool = True) -> None:
    if source not in ("imu", "usb"):
        raise SystemExit("flash wants imu or usb")
    original = INI.read_text(encoding="utf-8")
    updated = original
    for wanted, flag, value, name in ((raw, RAW_FLAG, "1", "ICESENSE_RAW_LOG"),
                                      (wifi_off, LIVE_FLAG, "0", "ICESENSE_LIVE")):
        if not wanted:
            continue
        updated, count = flag.subn(r"\g<1>" + value, updated)
        if count < 1:
            raise SystemExit(f"{INI} has no {name}")
        print(f"{name}={value} for this flash ({count} flags)")
    pio = pio_bin()
    suffix = "_usb" if source == "usb" else ""
    try:
        if updated != original:
            INI.write_text(updated, encoding="utf-8")
        for env in (f"portenta_h7_m4{suffix}", f"portenta_h7_m7{suffix}"):
            print(f"\n--- {env} ---")
            cmd = [pio, "run", "-e", env] + (["-t", "upload"] if upload else [])
            result = subprocess.run(cmd, cwd=ROOT)
            if result.returncode != 0:
                raise SystemExit(result.returncode)
    finally:
        if updated != original:
            INI.write_text(original, encoding="utf-8")
    if not upload:
        print("\nBuilt, not flashed.")
        return
    print("\nDone. Network IceSense, password icesense, page http://192.168.4.1")
    print("Raw log " + ("on: the page downloads the report and the raw log." if raw else "off: the page downloads only the report."))
    print("Wi-Fi " + ("off during the training: back on with the results at the end." if wifi_off
                      else "on during the training: the page follows it live."))


def command_report(path: str | None) -> None:
    raw = Path(path).read_text() if path else sys.stdin.read()
    print(json.dumps(json.loads(raw), indent=2))


def main() -> None:
    args = sys.argv[1:]
    if not args or args[0] == "send":
        command_send()
        return
    command = args[0]
    if command in ("flash", "build"):
        options = args[2:]
        if len(args) < 2 or any(o not in ("raw", "wifi-off") for o in options) or len(set(options)) != len(options):
            raise SystemExit(f"usage: inject_real_data.py {command} imu|usb [raw] [wifi-off]")
        command_flash(args[1], "raw" in options, "wifi-off" in options, upload=command == "flash")
    elif command == "send":
        command_send()
    elif command == "report":
        command_report(args[1] if len(args) == 2 else None)
    else:
        raise SystemExit("with no arguments it sends a log; otherwise: flash, build, report")


if __name__ == "__main__":
    main()
