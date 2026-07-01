# Research: Battery Band Threshold Recalibration

**Feature**: `003-battery-band-thresholds`  
**Date**: 2026-06-30

## Decision: New threshold table

| Constant | Old (mV) | New (mV) | Rationale |
|----------|----------|----------|-----------|
| LOW_ENTRY | 5400 | **4000** | Product requirement |
| LOW_EXIT | 5900 | **4300** | 300 mV hysteresis on charge recovery |
| CRITICAL | 5300 | **3800** | User-confirmed; load cutoff + pct 0% |
| CRITICAL_EXIT | 5600 | **4100** | 300 mV above critical; 100 mV gap below low entry |
| ABSENT_MIN | 4500 | **3500** | Allow valid samples down to critical |
| ADC_VALID_MIN | 4500 | **3500** | Match absent floor |
| VBAT_ENCODED_BASE | 5400 | **3800** | Align with critical (LoRa v1.4) |
| CHARGED / COUPLED_ABSENT | unchanged | unchanged | Full charge and J3-open ghost unchanged |

**Rationale**: Bench at ~5790 mV showed `batt=low` under old 5,4 V-class thresholds. New table keeps normal band until 4,0 V.

**Alternatives considered**:

- *Keep critical at 5,4 V, only move low*: Rejected — inconsistent ordering (low would be above critical).
- *Keep LoRa base 5400*: Rejected — `pct` and `vbat_encoded` would disagree with bands.

## Impact on discharge monitor

`t_to_low_sec` triggers when band reaches **low** (now 4000 mV). Sessions document deeper discharge before “low” alarm — expected.

## LoRa versioning

**Decision**: **v1.4** — byte 3 `vbat_encoded` base 3800 mV. Gateways infer from `mode_bat` + firmware version or decode table per contract.
