# Data Model: Stabilize VBAT and Discharge Monitoring

**Feature**: `002-battery-adc-discharge-monitor`  
**Date**: 2026-06-29  
**Extends**: [001 data-model](../001-emergency-luminaire-firmware/data-model.md)

## Overview

Adds validated ADC sampling and a discharge-session monitor without on-device health entities. Operating mode, battery band, and luminaire state machine from 001 are unchanged.

## New / Modified Entities

### ValidatedBatterySample

Transient per-tick input after platform conversion and range gate.

| Field | Type | Rule |
|-------|------|------|
| `raw_counts` | `uint16_t` | From `platform_adc_read(IO8)` |
| `pin_mv` | `uint32_t` | After calibration + pin clamp |
| `input_mv` | `uint32_t` | `pin_mv × BOARD_ADC_DIVIDER_RATIO` |
| `valid` | `bool` | `4500 ≤ input_mv ≤ 9000` |

Invalid samples MUST NOT update `FilteredBatteryVoltage`.

### FilteredBatteryVoltage

| Field | Type | Rule |
|-------|------|------|
| `filtered_mv` | `uint32_t` | EWMA 7/8 on valid samples only |
| `last_good_mv` | `uint32_t` | Held when burst all rejected |
| `ready` | `bool` | First valid sample seeds filter |

**Outputs**: `board_adc_readings_t.battery_mv` (product), `vbat_j3_mv` (raw last valid or last read for DBG).

### DischargeSession (in-memory only)

Replaces persisted `battery_health_session_record_t` / SOH view.

| Field | Type | Description |
|-------|------|-------------|
| `active` | `bool` | Load on in battery mode |
| `duration_sec` | `uint16_t` | Elapsed under load |
| `vbat_start_mv` | `uint16_t` | Filtered VBAT at session start |
| `vbat_end_mv` | `uint16_t` | Filtered VBAT at session end |
| `t_to_low_sec` | `uint16_t` | Time to `BATTERY_BAND_LOW`; `0xFFFF` if not reached |
| `slope_mv_per_min` | `int16_t` | Rolling 5 min slope |
| `valid` | `bool` | `duration_sec ≥ 10` and `vbat_start_mv > 0` |
| `completed` | `bool` | Pulse: set true one tick when session ends valid |

**State machine**:

```text
IDLE ──(battery_mode ∧ load_on ∧ !grace ∧ band OK)──► DISCHARGING
DISCHARGING ──(load_off ∨ !battery_mode ∨ band block)──► IDLE
                              └── on exit: if valid → completed pulse
```

### DischargeMonitorView (UART + telemetry trigger)

| Field | Type | UART map |
|-------|------|----------|
| `sess_dur` | `uint16_t` | `sess_dur` |
| `t_to_low_sec` | `uint16_t` | `t_low` |
| `slope_mv_per_min` | `int16_t` | `slope` |
| `vbat_start_mv` | `uint16_t` | `vbat_start` |
| `vbat_end_mv` | `uint16_t` | `vbat_end` |
| `session_ended` | `bool` | Triggers LoRa `discharge_session_end` |

**Removed entities** (retired):

- `battery_health_t` (good/degraded/replace)
- `soh_pct` / baseline `t_to_low`
- `battery_health_blob_t` / flash `BHS1`

### TelemetrySnapshot v1.3

Extends 001 `telemetry_snapshot_t`:

| Field | Change |
|-------|--------|
| `battery_soh_pct` | **Removed** → use `vbat_encoded` derived at encode time |
| `health_session_end` | **Renamed** → `discharge_session_end` |
| `mains_rail` | Unchanged (mains mode byte 3) |
| `battery_pct` | Unchanged; from filtered VBAT |

Encode byte 3:

```text
if mode_battery: byte3 = vbat_encoded(filtered_mv)
else:            byte3 = mains_rail
```

## Validation Rules

- FR-001: `valid` false → skip EWMA update.
- FR-003: Product `vbat_mv` MUST equal `filtered_mv` when `ready`.
- FR-005–007: Session fields updated only in `DISCHARGING`; `completed` only if `valid`.
- FR-009: No flash write on session end.
- FR-010: UART encoder MUST NOT emit `health` or `soh` keys.

## Relationships

```text
ValidatedBatterySample ──► FilteredBatteryVoltage ──► BatteryBand / battery_pct
                                                      ──► uart_diag vbat_mv
                                                      ──► telemetry vbat_encoded

DischargeSession ──► DischargeMonitorView ──► uart_diag session fields
                                            ──► telemetry discharge_session_end
```

## 001 entities unchanged

`OperatingMode`, `BatteryBand`, `LuminaireState`, mains filter, button policy, LoRa radio parameters — see 001 data-model.
