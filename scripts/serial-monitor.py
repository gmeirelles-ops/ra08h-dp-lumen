#!/usr/bin/env python3
"""Serial monitor for dp-lumen UART diagnostic (J2 @ 115200).

Keeps DTR/RTS low so opening the port does not reset the board or enter BOOT.
Prints every complete line; optional --dp-only hides non DP-LUMEN lines.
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


def stream_lines(ser: serial.Serial, dp_only: bool, profile_only: bool,
                 log_file) -> None:
    buf = bytearray()
    started = time.time()
    warned_idle = False
    saw_dp = False

    while True:
        chunk = ser.read(4096)
        if chunk:
            buf.extend(chunk)
        elif not saw_dp and not warned_idle and (time.time() - started) >= 10.0:
            print(
                "\n[hint] Sem mais linhas DP-LUMEN após 10 s.\n"
                "  • Pulse RST na placa (monitor não reseta sozinho).\n"
                "  • Ative DP_LUMEN_MONITOR_LOG em diag_config.h e rode: "
                "ra08h-action.sh flash (rebuild+flash).\n"
                "  • reset_reason=bor = queda de tensão — confira VBAT/mains.\n"
                "  • LoRa TX só após ~60 s de boot (supressão inicial).",
                file=sys.stderr,
            )
            warned_idle = True

        while b"\n" in buf:
            pos = buf.index(b"\n")
            line = bytes(buf[: pos + 1])
            del buf[: pos + 1]

            if line.startswith(LINE_PREFIX):
                saw_dp = True

            if dp_only and not line.startswith(LINE_PREFIX):
                continue

            if profile_only and b"DP-LUMEN PROFILE" not in line:
                continue

            sys.stdout.buffer.write(line)
            sys.stdout.buffer.flush()

            if log_file is not None:
                log_file.buffer.write(line)
                log_file.buffer.flush()


def main() -> int:
    parser = argparse.ArgumentParser(description="dp-lumen UART diagnostic monitor")
    parser.add_argument("-p", "--port", default="/dev/ttyUSB0")
    parser.add_argument("-b", "--baud", type=int, default=115200)
    parser.add_argument(
        "--dp-only",
        action="store_true",
        help="Hide lines that do not start with DP-LUMEN",
    )
    parser.add_argument(
        "--profile-only",
        action="store_true",
        help="Show/save only DP-LUMEN PROFILE lines (~1 line / 2 min)",
    )
    parser.add_argument(
        "-o",
        "--log",
        metavar="FILE",
        help="Append every emitted line to FILE (full session, not terminal scrollback)",
    )
    args = parser.parse_args()

    print(f"Monitor: {args.port} @ {args.baud} baud (UART diag J2)")
    if args.log:
        print(f"Log file: {args.log}")
    if args.profile_only:
        print("Filter: PROFILE lines only (charge/discharge documentation)")
    print("DTR/RTS held low — no auto-reset. Ctrl+C to exit.")
    print("-" * 60)

    log_fh = None
    if args.log:
        log_fh = open(args.log, "ab")

    try:
        ser = open_port(args.port, args.baud)
    except serial.SerialException as exc:
        if log_fh is not None:
            log_fh.close()
        print(f"error: {exc}", file=sys.stderr)
        return 1

    try:
        with ser:
            stream_lines(ser, args.dp_only, args.profile_only, log_fh)
    except KeyboardInterrupt:
        print("\n--- monitor closed ---")
        if args.log:
            print(f"--- log saved: {args.log} ---")
    except serial.SerialException as exc:
        print(f"\nerror: {exc}", file=sys.stderr)
        return 1
    finally:
        if log_fh is not None:
            log_fh.close()

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
