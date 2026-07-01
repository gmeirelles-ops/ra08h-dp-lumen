# Implementation Plan: Battery Band Threshold Recalibration

**Branch**: `003-battery-band-thresholds` | **Date**: 2026-06-30 | **Spec**: [spec.md](./spec.md)

## Summary

Recalibrate UP645 6V VBAT bands: **low @ 4000 mV**, **critical @ 3800 mV**, align ADC valid floor, `battery_pct`, and LoRa **v1.4** `vbat_encoded` base. Constants-only change in `battery_band.h` and aligned headers.

## Technical Context

**Language**: C11 (firmware), Python 3 (host scripts)  
**Platform**: RA-08H / ASR6601 (`sdk/ra08h-dp-lumen`)  
**Testing**: `bash scripts/run-host-tests.sh`, `make` in SDK, bench QS-003

## Constitution Check

- [x] GPIO / divider unchanged
- [x] Mode separation unchanged (new thresholds only)
- [x] Constitution amended: critical ≤ 3,8 V
- [x] LoRa v1.4 documented

## Project Structure

```text
components/domain/battery_band.h    # threshold constants
components/domain/telemetry.h       # VBAT_ENCODED base
components/drivers/board_adc.h      # valid min mV
tests/unit/test_battery_band.c
tests/unit/test_telemetry_codec.c
scripts/decode-gateway-line.py
specs/003-battery-band-thresholds/
```

## Threshold table (canonical)

| Constant | mV |
|----------|-----|
| CHARGED | 6700 |
| CHARGED_EXIT | 6600 |
| LOW_ENTRY | 4000 |
| LOW_EXIT | 4300 |
| CRITICAL | 3800 |
| CRITICAL_EXIT | 4100 |
| ABSENT_MIN | 3500 |
| ADC_VALID_MIN | 3500 |
| VBAT_ENCODED_BASE | 3800 |
