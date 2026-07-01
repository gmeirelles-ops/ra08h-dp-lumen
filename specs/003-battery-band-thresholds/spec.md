# Feature Specification: Battery Band Threshold Recalibration

**Feature**: `003-battery-band-thresholds`  
**Created**: 2026-06-30  
**Status**: Approved for implementation  
**Supersedes (partial)**: VBAT band constants in `001-emergency-luminaire-firmware` and LoRa v1.3 `vbat_encoded` base in `002-battery-adc-discharge-monitor`

## Problem

Bench soak showed `batt=low` and red LED at ~5,79 V while the pack was still in a usable normal range. Product owner requires **low band at 4,0 V** (4000 mV) with **critical at 3,8 V** (3800 mV).

## Breaking change

Devices flashed with firmware implementing this spec will:

- Report `batt=low` and `led.battery` ON only at ≤4,0 V (was ~5,4 V).
- Use `pct=0%` and `vbat_encoded` base at **3800 mV** (was 5400 mV) — gateways must decode **LoRa v1.4**.

GPIO, ADC divider, and state-machine logic are unchanged; only threshold constants and aligned telemetry bases change.

## User Scenarios & Testing

### User Story 1 — Normal operation until 4 V (Priority: P1)

**Why**: Avoid false low-battery indication during charge and normal use.

**Independent Test**: QS-003-01 with multimeter at 5,5 V on mains.

**Acceptance Scenarios**:

1. **Given** mains present and filtered VBAT ≈5500 mV, **When** state is sampled, **Then** `batt=normal` and `led.battery` is OFF.
2. **Given** VBAT drops to 3950 mV, **When** band is classified, **Then** `batt=low` and `led.battery` is ON.

### User Story 2 — Critical cutoff at 3,8 V (Priority: P1)

**Why**: Safe load cutoff before deep discharge.

**Independent Test**: QS-003-03.

**Acceptance Scenarios**:

1. **Given** battery-emergency mode and VBAT ≤3800 mV, **When** `btn.power` is pressed, **Then** load stays OFF and `batt=critical`.
2. **Given** VBAT ≤3800 mV, **When** telemetry is built, **Then** `battery_pct=0`.

### User Story 3 — Telemetry alignment (Priority: P2)

**Why**: Gateway and backend must decode voltage consistently with bands.

**Independent Test**: QS-003-05.

**Acceptance Scenarios**:

1. **Given** battery-emergency mode and filtered VBAT 5750 mV, **When** LoRa frame is encoded, **Then** byte 3 uses `vbat_encoded` with base 3800 mV (v1.4).
2. **Given** same VBAT, **When** `battery_pct` is computed, **Then** value matches linear map 3800 mV→0%, 6700 mV→100%.

## Functional Requirements

- **FR-001**: `BATTERY_MV_LOW_ENTRY` MUST be **4000** mV.
- **FR-002**: `BATTERY_MV_CRITICAL` MUST be **3800** mV.
- **FR-003**: Hysteresis exits: `LOW_EXIT=4300`, `CRITICAL_EXIT=4100`, `CHARGED/CHARGED_EXIT` unchanged (6700/6600).
- **FR-004**: `BATTERY_MV_ABSENT_MIN` and `BOARD_ADC_BATTERY_VALID_MIN_MV` MUST be **3500** mV.
- **FR-005**: `battery_pct_classify` MUST map 3800 mV→0%, 6700 mV→100% (linear).
- **FR-006**: `TELEMETRY_VBAT_ENCODED_BASE_MV` MUST be **3800** (LoRa v1.4).
- **FR-007**: Coupled-absent window (6000–6699 mV with mains) MUST remain unchanged.
- **FR-008**: Constitution MUST state critical band as VBAT ≤ **3,8 V**.

## Success Criteria

- **SC-001**: At 5,5 V bench, zero `batt=low` for ≥30 min mains soak (documented).
- **SC-002**: At 3,95 V, UART shows `batt=low`; at 3,75 V, `batt=critical`.
- **SC-003**: Host unit tests and device build pass after constant updates.
- **SC-004**: `decode-gateway-line.py` decodes v1.4 `vbat_mv` with base 3800.

## Edge Cases

- VBAT 3500–3799 mV: valid ADC sample, classified absent or critical per hysteresis.
- Recovery from critical: voltage must exceed 4100 mV to leave critical band.
- `t_to_low` in discharge monitor now measures time until 4,0 V, not 5,4 V.
