#!/usr/bin/env python3
"""Decode ra08h-dp-comm gateway UART lines (Base64) for QS-09.

The gateway app.c forwards LoRa payload bytes (after checksum OK + crypt inverse)
as Base64, with one trailing RSSI byte appended before encoding.

Supported formats (auto-detected by payload length):

  dp-lumen v1.0: 3-byte payload + RSSI
  dp-lumen v1.1: 4-byte payload + RSSI
  legacy (2023): ChipId[8] + BTN_TYPE + battery_raw + btn0..3 (10–14 B) + RSSI

Contract: specs/001-emergency-luminaire-firmware/contracts/telemetry-lora.md
  specs/002-battery-adc-discharge-monitor/contracts/telemetry-lora-v13.md (legacy base 5400)
  specs/003-battery-band-thresholds/contracts/telemetry-lora-v14.md (base 3800)
"""
from __future__ import annotations

import argparse
import base64
import binascii
import sys
import time
from dataclasses import dataclass
from typing import Protocol, Union

try:
    import serial
except ImportError:  # pragma: no cover
    serial = None  # type: ignore

PRODUCT_ID_DP_LUMEN = 4
MAINS_RAIL_BASE_MV = 8000
MAINS_RAIL_STEP_MV = 16
VBAT_ENCODED_BASE_MV_V14 = 3800
VBAT_ENCODED_BASE_MV_V13 = 5400
VBAT_ENCODED_STEP_MV = 8
BATTERY_PCT_BASE_MV = 3800
BATTERY_PCT_FULL_MV = 6700

FLAG_MAINS = 0x01
FLAG_LOAD = 0x02
FLAG_PANIC = 0x04
FLAG_LED_STATUS = 0x08
FLAG_LED_BATTERY = 0x10
FLAG_LED_LOAD = 0x20
FLAG_MODE_BATTERY = 0x40
FLAG_DISCHARGE_SESSION_END = 0x80

LEGACY_PAYLOAD_MIN = 10
LEGACY_PAYLOAD_MAX = 14


class DecodedFrame(Protocol):
    def format_line(self) -> str: ...


@dataclass(frozen=True)
class DecodedDpLumen:
    product_id: int
    flags: int
    battery_pct: int
    byte3: int
    rssi: int
    version: str

    @property
    def mains_rail(self) -> int:
        return self.byte3 if not self.mode_battery else 0

    @property
    def vbat_encoded(self) -> int:
        return self.byte3 if self.mode_battery else 0

    @property
    def mains_present(self) -> bool:
        return bool(self.flags & FLAG_MAINS)

    @property
    def load_on(self) -> bool:
        return bool(self.flags & FLAG_LOAD)

    @property
    def panic_active(self) -> bool:
        return bool(self.flags & FLAG_PANIC)

    @property
    def led_status(self) -> bool:
        return bool(self.flags & FLAG_LED_STATUS)

    @property
    def led_battery(self) -> bool:
        return bool(self.flags & FLAG_LED_BATTERY)

    @property
    def led_load(self) -> bool:
        return bool(self.flags & FLAG_LED_LOAD)

    @property
    def mode_battery(self) -> bool:
        return bool(self.flags & FLAG_MODE_BATTERY)

    @property
    def discharge_session_end(self) -> bool:
        return bool(self.flags & FLAG_DISCHARGE_SESSION_END)

    @property
    def mains_mv(self) -> int:
        if self.mains_present and self.mains_rail > 0:
            return MAINS_RAIL_BASE_MV + self.mains_rail * MAINS_RAIL_STEP_MV
        return 0

    @property
    def vbat_mv(self) -> int:
        if self.mode_battery:
            base = (
                VBAT_ENCODED_BASE_MV_V14
                if self.version == "v1.4"
                else VBAT_ENCODED_BASE_MV_V13
            )
            return base + self.vbat_encoded * VBAT_ENCODED_STEP_MV
        return 0

    def format_line(self) -> str:
        parts = [
            f"DP-LUMEN-GW id={self.product_id} ver={self.version}",
            f"mains={int(self.mains_present)} load={int(self.load_on)}",
            f"panic={int(self.panic_active)} pct={self.battery_pct}",
            f"led_s={int(self.led_status)} led_b={int(self.led_battery)}",
            f"led_l={int(self.led_load)} mode_bat={int(self.mode_battery)}",
        ]
        if self.mode_battery:
            parts.append(f"vbat_enc={self.vbat_encoded} vbat_mv={self.vbat_mv}")
            parts.append(f"sess_end={int(self.discharge_session_end)}")
        else:
            parts.append(f"mains_rail={self.mains_rail} mains_mv={self.mains_mv}")
        parts.append(f"rssi={self.rssi} flags=0x{self.flags:02x}")
        return " ".join(parts)


@dataclass(frozen=True)
class DecodedLegacy:
    chip_id: bytes
    btn_type: int
    battery_raw: int
    buttons: tuple[int, ...]
    rssi: int

    @property
    def chip_id_hex(self) -> str:
        return self.chip_id.hex()

    def format_line(self) -> str:
        if self.buttons:
            btn_s = ",".join(str(b) for b in self.buttons)
        else:
            btn_s = "-"
        return (
            f"LEGACY-GW ver=legacy chip_id={self.chip_id_hex} "
            f"btn_type={self.btn_type} battery_raw={self.battery_raw} "
            f"btns=[{btn_s}] rssi={self.rssi}"
        )


def b64decode_gateway(token: str) -> bytes:
    try:
        return base64.b64decode(token, validate=True)
    except (binascii.Error, ValueError):
        pad = "=" * ((4 - len(token) % 4) % 4)
        return base64.b64decode(token + pad)


def split_rssi(raw: bytes) -> tuple[bytes, int]:
    if len(raw) < 2:
        raise ValueError(f"too short after base64 decode ({len(raw)} bytes)")
    rssi_byte = raw[-1]
    rssi = rssi_byte if rssi_byte < 128 else rssi_byte - 256
    return raw[:-1], rssi


def decode_dp_lumen(payload: bytes, rssi: int) -> DecodedDpLumen:
    plen = len(payload)
    if plen == 3:
        version = "v1.0"
        product_id, flags, battery_pct = payload
        byte3 = 0
    elif plen == 4:
        product_id, flags, battery_pct, byte3 = payload
        version = "v1.4" if (flags & FLAG_MODE_BATTERY) else "v1.1"
    else:
        raise ValueError(f"unexpected dp-lumen payload length {plen}")

    return DecodedDpLumen(
        product_id=product_id,
        flags=flags,
        battery_pct=battery_pct,
        byte3=byte3,
        rssi=rssi,
        version=version,
    )


def decode_legacy(payload: bytes, rssi: int) -> DecodedLegacy:
    plen = len(payload)
    if plen < LEGACY_PAYLOAD_MIN or plen > LEGACY_PAYLOAD_MAX:
        raise ValueError(
            f"unexpected legacy payload length {plen} "
            f"(expect {LEGACY_PAYLOAD_MIN}..{LEGACY_PAYLOAD_MAX})"
        )

    return DecodedLegacy(
        chip_id=bytes(payload[0:8]),
        btn_type=payload[8],
        battery_raw=payload[9],
        buttons=tuple(payload[10:plen]),
        rssi=rssi,
    )


def decode_gateway_line(line: str) -> Union[DecodedDpLumen, DecodedLegacy]:
    """Decode one gateway UART line (Base64 payload + trailing RSSI byte)."""
    token = line.strip()
    if not token:
        raise ValueError("empty line")

    if token.upper().startswith(("DP-LUMEN-GW", "LEGACY-GW")):
        raise ValueError("line already decoded")

    raw = b64decode_gateway(token)
    payload, rssi = split_rssi(raw)
    plen = len(payload)

    if plen in (3, 4):
        return decode_dp_lumen(payload, rssi)
    if LEGACY_PAYLOAD_MIN <= plen <= LEGACY_PAYLOAD_MAX:
        return decode_legacy(payload, rssi)

    raise ValueError(
        f"unexpected payload length {plen} "
        f"(expect dp-lumen 3/4 or legacy {LEGACY_PAYLOAD_MIN}..{LEGACY_PAYLOAD_MAX})"
    )


def run_self_test() -> int:
    """Golden vectors for dp-lumen and legacy relay formats."""
    cases: list[tuple[str, list[int], int]] = [
        ("dp-lumen AC idle", [4, 0x09, 100, 187], -72),
        ("dp-lumen battery emergency", [4, 0x50, 67, 243], -80),
        ("dp-lumen battery session end", [4, 0xD0, 67, 243], -81),
        ("dp-lumen critical + mains", [4, 0x09, 0, 149], -65),
        ("dp-lumen v1.0", [4, 0x03, 55], -70),
        (
            "legacy full (user capture)",
            [0x12, 0x08, 0x8E, 0xAC, 0x01, 0x32, 0xB2, 0xC2, 1, 0x58, 1, 1, 1, 1],
            -67,
        ),
        (
            "legacy no buttons",
            [0x12, 0x08, 0x8E, 0xAC, 0x01, 0x32, 0xB2, 0xC2, 1, 0x58],
            -70,
        ),
    ]
    failed = 0
    for name, payload, rssi in cases:
        rssi_byte = rssi if rssi >= 0 else rssi + 256
        token = base64.b64encode(bytes(payload + [rssi_byte])).decode("ascii")
        try:
            decoded = decode_gateway_line(token)
            print(f"OK  {name}: {decoded.format_line()}")
        except ValueError as exc:
            print(f"FAIL {name}: {exc}", file=sys.stderr)
            failed += 1

    # Known user line (must match legacy full case)
    try:
        decoded = decode_gateway_line("EgiOrAEyssIBWAEBAQG9")
        if not isinstance(decoded, DecodedLegacy):
            raise ValueError("expected legacy frame")
        print(f"OK  user line: {decoded.format_line()}")
    except ValueError as exc:
        print(f"FAIL user line: {exc}", file=sys.stderr)
        failed += 1

    return 1 if failed else 0


def open_gateway_serial(port: str, baud: int) -> "serial.Serial":
    if serial is None:
        raise RuntimeError("pyserial not installed (pip install pyserial)")
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.timeout = 0.2
    ser.rtscts = False
    ser.dsrdtr = False
    ser.open()
    ser.dtr = False
    ser.rts = False
    time.sleep(0.15)
    ser.reset_input_buffer()
    return ser


def stream_serial(port: str, baud: int) -> int:
    ser = open_gateway_serial(port, baud)
    print(
        f"[decode-gateway] {port} @ {baud} — dp-lumen v1.0/v1.1 + legacy…",
        file=sys.stderr,
    )
    print(
        "[decode-gateway] Ctrl+C to stop. Gateway reset (USB drop) is normal on ra08h-dp-comm.",
        file=sys.stderr,
    )
    buf = ""
    legacy_warned = False
    try:
        while True:
            try:
                chunk = ser.read(4096)
            except serial.SerialException as exc:
                print(
                    f"\n[decode-gateway] serial lost on {port}: {exc}\n"
                    "  • Gateway may have reset (OnRxError/OnTxDone in stock app.c).\n"
                    "  • Re-plug USB or wait ~2 s and re-run this command.\n"
                    "  • Close other programs using the same port.",
                    file=sys.stderr,
                )
                return 1

            if not chunk:
                continue
            buf += chunk.decode("ascii", errors="ignore")
            while "\n" in buf or "\r" in buf:
                for sep in ("\r\n", "\n", "\r"):
                    if sep in buf:
                        line, buf = buf.split(sep, 1)
                        break
                else:
                    break
                line = line.strip()
                if not line:
                    continue
                try:
                    decoded = decode_gateway_line(line)
                    print(decoded.format_line())
                    if isinstance(decoded, DecodedLegacy) and not legacy_warned:
                        legacy_warned = True
                        print(
                            "[note] LEGACY frames no ar — outro nó ou firmware antigo. "
                            "dp-lumen v1.1 = DP-LUMEN-GW id=4 ver=v1.1.",
                            file=sys.stderr,
                        )
                except ValueError as exc:
                    print(f"[skip] {exc}: {line[:48]!r}", file=sys.stderr)
    except KeyboardInterrupt:
        print("\n[decode-gateway] stopped", file=sys.stderr)
        return 0
    finally:
        try:
            ser.close()
        except serial.SerialException:
            pass


def main() -> int:
    parser = argparse.ArgumentParser(
        description=(
            "Decode ra08h-dp-comm Base64 UART lines "
            "(dp-lumen v1.0/v1.1 + legacy ChipId frames)."
        )
    )
    parser.add_argument(
        "line",
        nargs="?",
        help="Single Base64 line from gateway UART (default: read stdin lines)",
    )
    parser.add_argument(
        "--serial",
        metavar="PORT",
        help="Read gateway UART continuously (e.g. /dev/ttyUSB1)",
    )
    parser.add_argument(
        "--baud",
        type=int,
        default=9600,
        help="Serial baud for --serial (default: 9600, ra08h-dp-comm)",
    )
    parser.add_argument(
        "--self-test",
        action="store_true",
        help="Run built-in golden decode checks",
    )
    args = parser.parse_args()

    if args.self_test:
        return run_self_test()

    if args.serial:
        return stream_serial(args.serial, args.baud)

    if args.line:
        try:
            print(decode_gateway_line(args.line).format_line())
        except ValueError as exc:
            print(f"error: {exc}", file=sys.stderr)
            return 1
        return 0

    exit_code = 0
    for line in sys.stdin:
        line = line.strip()
        if not line:
            continue
        try:
            print(decode_gateway_line(line).format_line())
        except ValueError as exc:
            print(f"error: {exc}: {line[:48]!r}", file=sys.stderr)
            exit_code = 1
    return exit_code


if __name__ == "__main__":
    sys.exit(main())
