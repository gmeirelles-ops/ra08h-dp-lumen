#!/usr/bin/env python3
"""Release BOOT and pulse RST after flash so firmware runs (no manual RST)."""
from __future__ import annotations

import argparse
import os
import sys
import time

import serial


def run_app_reset(port: str, profile: str) -> None:
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 1
    ser.rtscts = False
    ser.dsrdtr = False
    ser.open()
    try:
        # Normal boot: IO2/BOOT low, then reset pulse.
        ser.dtr = False
        ser.rts = False
        time.sleep(0.05)

        if profile == "dtr_cap":
            ser.dtr = True
            time.sleep(0.05)
            ser.dtr = False
            time.sleep(0.35)
        else:
            ser.rts = True
            time.sleep(0.1)
            ser.rts = False
            time.sleep(0.35)

        ser.dtr = False
        ser.rts = False
    finally:
        ser.close()


def main() -> int:
    parser = argparse.ArgumentParser(description="Post-flash reset into application")
    parser.add_argument(
        "-p",
        "--port",
        default=os.environ.get("SERIAL_PORT", "/dev/ttyUSB0"),
    )
    parser.add_argument(
        "--profile",
        default=os.environ.get("TREMO_RESET_MODE", "dtr_rts"),
        choices=("dtr_rts", "dtr_cap", "auto"),
        help="Must match flash wiring (auto -> dtr_rts)",
    )
    args = parser.parse_args()
    profile = "dtr_rts" if args.profile == "auto" else args.profile

    print(f"post-flash: BOOT low + reset on {args.port} ({profile})")
    try:
        run_app_reset(args.port, profile)
    except serial.SerialException as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    print("post-flash: firmware should be running — open Monitor @ 115200")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
