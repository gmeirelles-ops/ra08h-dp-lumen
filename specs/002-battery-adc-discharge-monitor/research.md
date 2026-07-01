# Research: Stabilize VBAT and Discharge Monitoring

**Feature**: `002-battery-adc-discharge-monitor`  
**Date**: 2026-06-29  
**Phase**: 0 — resolves Technical Context for ADC fix, discharge refactor, LoRa v1.3

## 1. Root cause — VBAT spikes (bench 2026-06-29)

**Decision**: Treat observed `pct`/`batt` flapping as **invalid ADC scaling + unfiltered EWMA**, not LoRa or classification bugs.

**Evidence**:

- `loop_diag_heartbeat` prints `adc.vbat_j3_mv` (raw) ≈ 5863 mV stable.
- `uart_diag_poll` prints `adc.battery_mv` (EWMA filtered) with values 2531069, 180689, 6649 mV interleaved with ~5930 mV.
- Gateway `battery_pct` tracks filtered path → 0 / 35–40 / 100 oscillation.

**Mechanism** (`platform_adc_counts_to_input_mv`):

```text
pin_v = ((1.2/4096)*counts - dco) / gain
```

- Lower bound clamp to 0 only; **no upper bound**.
- If `gain` from `adc_get_calibration_value` is too small, small count noise → huge mV.
- `board_adc` EWMA (7/8) ingests rejected-only-if-zero samples; one glitch poisons several ticks.

**Rationale**: Fixes at conversion + acquisition layer restore trust in band/pct without changing `battery_band` thresholds.

**Alternatives considered**:

- *Tighten absent band only*: masks symptom; does not stop EWMA pollution.
- *Median-of-8 instead of mean*: helpful but insufficient without range validation.
- *Disable EWMA*: rejects 001 smoothing benefit for legitimate slow drift.

**Action**: Three-layer defense (§2).

---

## 2. ADC defensive stack

**Decision**: Apply validation in order: (1) platform pin voltage clamp to physical ADC reference ceiling, (2) calibration gain sanity check with fallback `gain=1.0`, (3) per-sample mV range gate before EWMA in `board_adc`.

**Plausible J3 range** (aligned with `BATTERY_MV_ABSENT_MIN/MAX` and headroom):

| Gate | Value | Source |
|------|-------|--------|
| Reject below | 4500 mV | `BATTERY_MV_ABSENT_MIN` |
| Reject above | 9000 mV | Above absent-high 8500 mV + margin |

**EWMA hold**: If all samples in a burst rejected, **do not update** `s_bateria_filtrada_mv`; return last good filtered value. If no good value yet, return 0 and let band handle absent.

**Calibration guard**:

```text
if gain < 0.1f || gain > 10.0f || isnan(gain):
    log warning; gain = 1.0f; dco = 0.0f
```

Thresholds chosen to catch divide-by-near-zero without rejecting legitimate factory cal.

**Platform pin clamp** (before mV return):

```text
pin_v_max = 1.2f  // Vref-based full-scale at pin
clamp pin_v to [0, pin_v_max]
```

**Alternatives considered**:

- *Reject only at band layer*: too late — EWMA already corrupted.
- *Increase BOARD_ADC_SAMPLES to 16*: latency cost; does not fix invalid gain.

---

## 3. Discharge monitoring — remove on-device health

**Decision**: Rename `battery_discharge_health` → `battery_discharge_monitor`; keep session FSM and metrics; **delete** `battery_discharge_health_classify`, `battery_discharge_health_soh_from_session`, baseline persistence, and `battery_health_store`.

**Retained session fields**:

| Field | Description |
|-------|-------------|
| `duration_sec` | Load-on time in battery mode |
| `vbat_start_mv` / `vbat_end_mv` | Filtered VBAT at start/end |
| `t_to_low_sec` | Seconds until `BATTERY_BAND_LOW` while loaded |
| `slope_mv_per_min` | 5 min rolling window |

**Session rules** (unchanged from 001 FR-043): min 10 s; no start in boot grace or `absent`/`critical`; end on load off or mains return.

**Rationale**: Backend computes SOH and health policy from time series + session UART dumps + LoRa markers.

**Alternatives considered**:

- *Keep flash ring for offline*: rejected — wear, schema migration, duplicate of backend DB.
- *Keep SOH in RAM only*: still on-device judgment; user explicitly deferred to backend.

---

## 4. LoRa telemetry v1.3

**Decision**: Keep 4-byte payload; replace byte-3 SOH with `vbat_encoded` in battery mode; rename bit 7 to `discharge_session_end`.

**Encoding** (filtered `battery_mv`):

```text
vbat_encoded = clamp((vbat_mv - 5400) / 8, 0, 255)
decode: vbat_mv ≈ 5400 + vbat_encoded * 8
```

**Rationale**:

- Same dual-encoding pattern as `mains_rail` (proven in v1.1).
- Gives backend ±8 mV voltage when `battery_pct` is wrong due to band edges.
- Session-end uplink still 4 bytes — gateway relay unchanged.

**Alternatives considered**:

- *Extended 8-byte session payload*: rejected in spec — gateway + schedule cost.
- *Drop byte 3 in battery mode*: loses voltage snapshot; backend only has coarse pct.
- *Keep SOH*: contradicts product direction.

**Migration**: Host script decodes `vbat_encoded` when `mode_bat=1`; document v1.2 SOH as legacy in script comments.

---

## 5. UART product line

**Decision**: Replace `health=` / `soh=` with `sess_dur`, `t_low`, `slope`, `vbat_start`, `vbat_end`. Populate from last completed session (or active session for duration/slope while discharging).

**Rationale**: Field bench gets full session dump; aligns with constitution IV (actionable diagnostics).

**DBG lines**: Continue exposing raw `vbat_j3_mv` in `loop_diag` for ADC bring-up — not a product contract change.

---

## 6. Testing strategy

**Decision**:

| Layer | Test |
|-------|------|
| `board_adc` | Unit: inject outlier mV; assert EWMA unchanged |
| `platform_adc` | Unit/stub: invalid gain → fallback scale |
| `battery_discharge_monitor` | Unit: session start/stop; no SOH output |
| `telemetry_codec` | Unit: v1.3 encode battery mode + session bit |
| Bench | QS-002-01 soak; QS-002-04 discharge + gateway decode |

**Host stub**: `DP_LUMEN_PLATFORM_STUB` for domain/protocol tests; RA-08H build for integration.

---

## 7. Dependencies on 001

| 001 artifact | 002 action |
|--------------|------------|
| `battery_band.h` thresholds | Unchanged |
| `board_adc.h` divider ratio 11 | Unchanged |
| `telemetry-lora.md` v1.2 | Superseded byte-3 battery semantics by v1.3 contract |
| `uart-diagnostics.md` health fields | Superseded by 002 contract |
| FR-037–042 supervision | Unchanged |
| `implementation-notes.md` soak | Extend with QS-002 scenarios |
