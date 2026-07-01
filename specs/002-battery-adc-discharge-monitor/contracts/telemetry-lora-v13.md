# Contract: LoRa Telemetry v1.3 (VBAT encoded — discharge session end)

**Feature**: `002-battery-adc-discharge-monitor`  
**Status**: Draft — supersedes v1.2 byte-3 battery semantics from [001 telemetry-lora.md](../../001-emergency-luminaire-firmware/contracts/telemetry-lora.md)  
**Gateway**: `ra08h-dp-comm` + `scripts/decode-gateway-line.py`

## Purpose

Keep the **4-byte** application payload and 5-byte on-air frame while:

1. Replacing on-device SOH in byte 3 with encoded battery voltage in battery-emergency mode.
2. Renaming flag bit 7 to `discharge_session_end` (same trigger semantics as v1.2 `health_session`).

Backend judges battery health; firmware supplies percentage, encoded voltage, and session-end markers.

## Payload layout (unchanged size)

| Offset | Field | Description |
|--------|-------|-------------|
| 0 | `product_id` | `4` (dp-lumen) |
| 1 | `status_flags` | See bit map |
| 2 | `battery_pct` | 0–100 % from filtered VBAT (5.4 V → 0 %, 6.7 V → 100 %) |
| 3 | `mains_rail` **or** `vbat_encoded` | Mode-dependent (dual encoding) |

## `status_flags` (byte 1)

| Bit | Name | Source |
|-----|------|--------|
| 0 | `mains_present` | Mains filter |
| 1 | `load_on` | Load state |
| 2 | `panic_active` | Reserved (0) |
| 3 | `led_status` | Status LED |
| 4 | `led_battery` | Low-battery LED |
| 5 | `led_load` | Load/charged LED |
| 6 | `mode_battery` | 1 = battery-emergency |
| 7 | `discharge_session_end` | 1 = uplink triggered by valid discharge session completion |

## Byte 3 dual encoding

```text
if mode_battery (flag bit 6):
    byte3 = vbat_encoded
else:
    byte3 = mains_rail    // unchanged from v1.1
```

### `mains_rail` (mains-present mode)

```text
mains_rail = clamp( (mains_mv - 8000) / 16, 0, 255 )
decode: mains_mv ≈ 8000 + mains_rail * 16  (±16 mV)
```

### `vbat_encoded` (battery-emergency mode) — **new in v1.3**

Uses **filtered** battery voltage (same source as `battery_pct`):

```text
vbat_encoded = clamp( (vbat_mv - 5400) / 8, 0, 255 )
decode: vbat_mv ≈ 5400 + vbat_encoded * 8  (±8 mV)
```

5400 mV aligned with critical band in v1.3 firmware (001/002). **Superseded by v1.4**
(base **3800 mV**) in [telemetry-lora-v14.md](../../003-battery-band-thresholds/contracts/telemetry-lora-v14.md).

## Transmission triggers

Unchanged from 001 except:

- **Discharge session end**: immediate uplink when a valid session completes (`discharge_session_end` = 1). Replaces v1.2 health-session uplink carrying SOH.
- Heartbeat (15 min) and on-change rules unchanged.

## Migration

| Version | Byte 3 in battery mode | Bit 7 |
|---------|------------------------|-------|
| v1.1 | ignored / mains_rail | — |
| v1.2 | `battery_soh_pct` | `health_session` |
| v1.3 | `vbat_encoded` | `discharge_session_end` |

Gateways decoding only v1.1 still work on bytes 0–2. Host script MUST distinguish v1.2 vs v1.3 by product firmware version or decode both byte-3 interpretations when `mode_battery=1`.

## Retired (v1.2)

- `battery_soh_pct` in byte 3
- On-device SOH driving telemetry
- `health_session` name (replaced by `discharge_session_end`)
