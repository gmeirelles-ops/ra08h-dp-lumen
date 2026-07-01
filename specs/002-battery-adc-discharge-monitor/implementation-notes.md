# Implementation Notes — 002 Battery ADC & Discharge Monitor

**Feature**: `specs/002-battery-adc-discharge-monitor`  
**Date**: 2026-06-29

## Summary

- ADC battery path rejects samples outside 4500–9000 mV before EWMA; holds last good filtered value.
- Platform ADC calibration gain clamped; pin voltage capped before divider scaling.
- `battery_discharge_health` + `battery_health_store` (BHS1) removed; `battery_discharge_monitor` retains session metrics only.
- LoRa telemetry **v1.3**: byte 3 = `vbat_encoded` in battery mode; bit 7 = `discharge_session_end`.
- UART product lines expose session fields (`sess_dur`, `t_low`, `slope`, `vbat_start`, `vbat_end`) instead of `health`/`soh`.

## Host validation

| Check | Command | Result |
|-------|---------|--------|
| Unit tests | `bash scripts/run-host-tests.sh` | **PASS** (8 tests) |
| Gateway decode | `python3 scripts/decode-gateway-line.py --self-test` | **PASS** |
| Device build | `cd sdk/ra08h-dp-lumen && make` | **PASS** (`text=27964`) |

## Hardware validation (pending bench)

| ID | Scenario | Pass criteria | Status |
|----|----------|---------------|--------|
| QS-002-01 | 30 min mains soak | Zero spurious `batt=absent` / `pct=0` while multimeter stable | **PENDING** |
| QS-002-03 | Discharge session | UART shows session fields; no `health=` / `soh=` | **PENDING** |
| QS-002-04/05 | Gateway v1.3 | `vbat_mv` from `vbat_enc`; mains byte-3 regression | **PENDING** |
| QS-002-06 | Full quickstart | QS-002-01 … QS-002-06 | **PENDING** |

### QS-002-01 soak log template

| Time | DBG `vbat_j3_mv` | UART `vbat_mv` | Gateway `pct` | Notes |
|------|------------------|----------------|---------------|-------|
| T+0 | | | | |
| T+15m | | | | |
| T+30m | | | | |

### QS-002-03 discharge session template

| Field | Value |
|-------|-------|
| `sess_dur` | |
| `t_low` | |
| `slope` | |
| `vbat_start` | |
| `vbat_end` | |
| LoRa `sess_end` | |

## Root cause (bench 2026-06-29)

Filtered `adc.battery_mv` spiked (e.g. 2531069 mV) while raw `vbat_j3_mv` stayed ~5863 mV — invalid calibration gain amplified noise into EWMA. Fix: reject out-of-range samples and guard platform scaling.
