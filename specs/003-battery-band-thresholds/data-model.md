# Data Model: Battery Band Thresholds

**Feature**: `003-battery-band-thresholds`

## Entity: `battery_band_thresholds`

Compile-time constants in `battery_band.h` (not NVS).

| Field | mV | Maps to band |
|-------|-----|--------------|
| `CHARGED` | 6700 | `BATTERY_BAND_CHARGED` |
| `CHARGED_EXIT` | 6600 | hysteresis |
| `LOW_ENTRY` | 4000 | `BATTERY_BAND_LOW` |
| `LOW_EXIT` | 4300 | hysteresis |
| `CRITICAL` | 3800 | `BATTERY_BAND_CRITICAL` |
| `CRITICAL_EXIT` | 4100 | hysteresis |
| `ABSENT_MIN` | 3500 | below → `ABSENT` |
| `ABSENT_MAX` | 8500 | above → `ABSENT` |

## Derived: `battery_pct`

Linear: `pct = (vbat_mv - 3800) * 100 / (6700 - 3800)` clamped 0–100.

## Derived: `vbat_encoded` (LoRa v1.4)

`enc = (vbat_mv - 3800) / 8`, clamp 0–255.

## Consumers

| Module | Use |
|--------|-----|
| `luminaire_sm` | critical → load off; led.battery on low/critical |
| `telemetry` | pct + vbat_encoded |
| `battery_discharge_monitor` | `t_to_low` at low band |
| `board_adc` | reject samples < 3500 mV before EWMA |

## State order (high → low voltage)

`charged` → `normal` → `low` → `critical` → `absent`
