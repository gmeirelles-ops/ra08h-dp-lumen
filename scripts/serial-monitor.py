#!/usr/bin/env python3
"""Serial monitor for dp-lumen UART diagnostic (J2 @ 115200).

Keeps DTR/RTS low so opening the port does not reset the board or enter BOOT.
Aligns on complete lines to avoid garbled partial frames when joining mid-stream.
"""
from __future__ import annotations

import argparse
import sys
import time

import serial

LINE_PREFIX = b"DP-LUMEN"


def open_port(port: str, baud: int) -> serial.Serial:
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.timeout = 0.1
    ser.rtscts = False
    ser.dsrdtr = False
    ser.open()
    ser.dtr = False
    ser.rts = False
    time.sleep(0.15)
    ser.reset_input_buffer()
    return ser


def is_valid_line(line: bytes) -> bool:
    return line.startswith(LINE_PREFIX)


def stream_lines(ser: serial.Serial) -> None:
    buf = bytearray()
    synced = False
    started = time.time()
    warned_idle = False

    while True:
        chunk = ser.read(4096)
        if chunk:
            buf.extend(chunk)
        elif not synced and not warned_idle and (time.time() - started) >= 10.0:
            print(
                "\n[hint] Sem linhas DP-LUMEN — pulse RST ou aguarde heartbeat (~10 s).",
                file=sys.stderr,
            )
            warned_idle = True

        while b"\n" in buf:
            pos = buf.index(b"\n")
            line = bytes(buf[: pos + 1])
            del buf[: pos + 1]

            if not synced:
                if not is_valid_line(line):
                    continue
                synced = True

            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()


def main() -> int:
    parser = argparse.ArgumentParser(description="dp-lumen UART diagnostic monitor")
    parser.add_argument("-p", "--port", default="/dev/ttyUSB0")
    parser.add_argument("-b", "--baud", type=int, default=115200)
    args = parser.parse_args()

    print(f"Monitor: {args.port} @ {args.baud} baud (UART diag J2)")
    print("DTR/RTS held low — no auto-reset. Ctrl+C to exit.")
    print("-" * 60)

    try:
        ser = open_port(args.port, args.baud)
    except serial.SerialException as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    try:
        with ser:
            stream_lines(ser)
    except KeyboardInterrupt:
        print("\n--- monitor closed ---")
    except serial.SerialException as exc:
        print(f"\nerror: {exc}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
