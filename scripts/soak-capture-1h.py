#!/usr/bin/env python3
"""Capture dp-lumen UART for a fixed duration with serial reconnect."""
from __future__ import annotations

import argparse
import sys
import time
from datetime import datetime, timezone
from pathlib import Path

import serial

LINE_PREFIX = b"DP-LUMEN"


def utc_now() -> str:
    return datetime.now(timezone.utc).strftime("%Y-%m-%d %H:%M:%S")


def open_port(port: str, baud: int) -> serial.Serial:
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.timeout = 0.25
    ser.rtscts = False
    ser.dsrdtr = False
    ser.open()
    ser.dtr = False
    ser.rts = False
    time.sleep(0.15)
    ser.reset_input_buffer()
    return ser


def capture(port: str, baud: int, duration_sec: int, log_path: Path, wait_port_sec: int) -> int:
    deadline = time.monotonic() + duration_sec
    wait_deadline = time.monotonic() + wait_port_sec
    ser: serial.Serial | None = None
    buf = bytearray()
    started_utc = utc_now()
    line_count = 0
    reconnects = 0

    log_path.parent.mkdir(parents=True, exist_ok=True)
    with log_path.open("w", encoding="utf-8", buffering=1) as out:
        out.write(f"# soak capture started {started_utc} UTC\n")
        out.write(f"# port={port} baud={baud} duration_sec={duration_sec}\n")

        while time.monotonic() < deadline:
            if ser is None:
                try:
                    ser = open_port(port, baud)
                    reconnects += 1
                    out.write(f"# serial open ok {utc_now()} UTC reconnects={reconnects}\n")
                except serial.SerialException as exc:
                    if time.monotonic() > wait_deadline:
                        out.write(f"# serial give up {utc_now()} UTC: {exc}\n")
                        break
                    time.sleep(2.0)
                    continue

            try:
                chunk = ser.read(4096)
            except serial.SerialException as exc:
                out.write(f"# serial lost {utc_now()} UTC: {exc}\n")
                try:
                    ser.close()
                except serial.SerialException:
                    pass
                ser = None
                time.sleep(1.0)
                continue

            if chunk:
                buf.extend(chunk)

            while b"\n" in buf:
                pos = buf.index(b"\n")
                line = bytes(buf[: pos + 1])
                del buf[: pos + 1]
                text = line.decode("utf-8", errors="replace")
                out.write(text)
                if line.startswith(LINE_PREFIX):
                    line_count += 1

        if ser is not None:
            try:
                ser.close()
            except serial.SerialException:
                pass

        ended_utc = utc_now()
        elapsed = duration_sec - max(0.0, deadline - time.monotonic())
        out.write(
            f"# soak capture ended {ended_utc} UTC lines_dp={line_count} "
            f"reconnects={reconnects} elapsed_sec={elapsed:.0f}\n"
        )

    meta = log_path.with_suffix(".meta")
    meta.write_text(
        f"started={started_utc}\nended={ended_utc}\nlines={line_count}\n"
        f"reconnects={reconnects}\nelapsed_sec={elapsed:.0f}\n",
        encoding="utf-8",
    )
    print(f"capture done: {log_path} lines={line_count} reconnects={reconnects}")
    return 0 if line_count > 0 else 1


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("-p", "--port", default="/dev/ttyUSB0")
    parser.add_argument("-b", "--baud", type=int, default=115200)
    parser.add_argument(
        "-d",
        "--duration",
        "--duration-sec",
        type=int,
        default=3600,
        metavar="SEC",
        help="Capture duration in seconds (default: 3600 = 1 h)",
    )
    parser.add_argument("-w", "--wait-port", type=int, default=600,
                        help="Seconds to retry opening port before give up")
    parser.add_argument("-o", "--output", type=Path, required=True)
    args = parser.parse_args()
    return capture(args.port, args.baud, args.duration, args.output, args.wait_port)


if __name__ == "__main__":
    raise SystemExit(main())
