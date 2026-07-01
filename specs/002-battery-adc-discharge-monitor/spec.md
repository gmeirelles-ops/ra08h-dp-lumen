# Feature Specification: Stabilize VBAT and Discharge Monitoring (No On-Device Health)

**Feature Branch**: `002-battery-adc-discharge-monitor`

**Created**: 2026-06-29

**Status**: Draft

**Supersedes (partial)**: [001-emergency-luminaire-firmware](../001-emergency-luminaire-firmware/spec.md) Phase 18 — FR-043 through FR-047 and the health-related portion of FR-052. US1 (emergency operation) and US2 (mains operation) from 001 remain unchanged.

**Input**: Stabilize battery voltage sensing so fleet telemetry and local diagnostics stop oscillating; remove on-device battery health judgment (good/degraded/replace, SOH, flash baseline); keep raw discharge session observables for the backend to evaluate battery condition.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Stable battery reading in normal operation (Priority: P1)

When the luminaire operates on mains with a healthy 6V battery installed, installers and fleet operators must see consistent battery band, percentage, and voltage — without spurious jumps to absent, charged, 0%, or 100% caused by invalid ADC samples.

**Why this priority**: Unstable readings currently propagate to LoRa `battery_pct` and mislead both field diagnostics and backend analytics. Fixing sensing is a prerequisite for trustworthy discharge monitoring.

**Independent Test**: Run a 30-minute soak on mains with battery installed; compare UART `vbat_mv` and gateway `pct` against a multimeter. No spurious band or percentage transitions when physical voltage is stable.

**Acceptance Scenarios**:

1. **Given** mains present and a battery reading ~5.9–6.0 V at J3, **When** the device runs for 30 minutes with load off, **Then** `batt` remains `normal` (or `charged` if applicable) without flipping to `absent` or `charged` due to single-sample spikes.
2. **Given** mains present and stable battery voltage, **When** gateway decodes consecutive uplinks, **Then** `battery_pct` varies by at most ±5 percentage points unless the physical voltage actually changes.
3. **Given** a multimeter on J3, **When** comparing to UART `vbat_mv` on heartbeat lines, **Then** reported voltage is within ±10% of the meter reading.
4. **Given** an isolated invalid ADC sample far outside the physical range of a 6V pack (e.g. equivalent to >9 V or <4.5 V at J3), **When** the sample is taken, **Then** band classification, filtered voltage, and telemetry are not updated by that sample alone.

---

### User Story 2 - Monitor discharge without judging health (Priority: P1)

When the luminaire discharges the battery in emergency mode with the load on, the firmware must record raw discharge session metrics and expose them in diagnostics — but must not classify battery health, compute SOH, or persist health history in flash. The backend will judge whether the pack is good or degraded.

**Why this priority**: On-device health scoring duplicates backend analytics, adds flash wear risk, and conflicts with the product decision to centralize battery assessment in the cloud.

**Independent Test**: Trigger a battery-emergency discharge with load on for at least 10 seconds; verify UART shows session fields and that `health`/`soh` are absent; verify no flash write to the former health page occurs.

**Acceptance Scenarios**:

1. **Given** battery-emergency mode with load on and valid starting band (`normal` or `low`, not `absent`/`critical`), **When** discharge runs, **Then** the firmware records `vbat_start_mv`, rolling `slope_mv_per_min`, and `t_to_low_sec` when the low band is reached.
2. **Given** a valid discharge session ending (load off or mains returns) with duration ≥10 s, **When** the session completes, **Then** UART exposes `sess_dur`, `t_low`, `slope`, `vbat_start`, and `vbat_end` for that session.
3. **Given** any completed session, **When** diagnostics are read, **Then** no field named `health` or `soh` appears on product UART lines.
4. **Given** a completed valid session, **When** the session ends, **Then** an immediate LoRa uplink is sent with the discharge-session-end flag set (see US3).
5. **Given** boot grace active or starting band is `absent`/`critical`, **When** load turns on, **Then** no discharge session starts.

---

### User Story 3 - LoRa telemetry v1.3 for backend analytics (Priority: P2)

Fleet operators and the backend must receive stable `battery_pct` on every uplink plus an encoded battery voltage when in battery-emergency mode, and a clear marker when a discharge session ends — without increasing the on-air frame size.

**Why this priority**: The backend needs time-series percentage plus voltage snapshots to reconstruct discharge curves and judge pack health; a 4-byte payload must remain compatible with existing gateway relay.

**Independent Test**: Decode gateway output during battery-emergency operation and after a discharge session; confirm `vbat_encoded` decodes to within ±8 mV of bench measurement and `discharge_session_end` is set on session-complete uplinks.

**Acceptance Scenarios**:

1. **Given** mains-present mode, **When** an uplink is sent, **Then** byte 3 carries `mains_rail` encoding unchanged from v1.1/v1.2.
2. **Given** battery-emergency mode, **When** an uplink is sent, **Then** byte 3 carries `vbat_encoded` (not SOH) per [telemetry-lora-v13.md](./contracts/telemetry-lora-v13.md).
3. **Given** a valid discharge session completes, **When** the immediate uplink is sent, **Then** status flag bit 7 (`discharge_session_end`) is 1.
4. **Given** a v1.1 gateway that ignores byte 3 semantics, **When** it receives v1.3 frames, **Then** bytes 0–2 still decode correctly (backward compatible at the relay layer).

---

### Edge Cases

- **Open J3 (no battery)**: `batt=absent`, `battery_pct=0`; no discharge session starts; LoRa still reports consistent absent state.
- **Coupled-absent with mains on**: Readings in the coupled-absent window (~6.0–6.6 V with no pack) still yield `batt=absent` per 001 research; must not oscillate when ADC is otherwise stable.
- **Session shorter than 10 s**: No session-complete uplink; session UART fields remain zero or reflect incomplete session per contract.
- **Mains returns during discharge**: Session ends; if duration ≥10 s, session-complete uplink fires once.
- **LoRa TX failure at session end**: Emergency operation and supervision loop continue; next heartbeat may retry state (per FR-038 from 001).
- **Single ADC glitch**: Does not shift EWMA filter, band, or telemetry for more than one supervision tick.

## Requirements *(mandatory)*

### Functional Requirements

**VBAT sensing stability**

- **FR-001**: Battery voltage samples outside the plausible physical range for an installed UP645 6V pack at J3 (below 4500 mV or above 9000 mV after divider scaling) MUST be discarded before they update filtered voltage, band classification, or telemetry.
- **FR-002**: ADC calibration failure MUST NOT amplify noise into multi-volt errors; the system MUST fall back to a safe default scale and remain diagnosable.
- **FR-003**: Filtered battery voltage (`vbat_mv` in product UART) MUST use only validated samples; a rejected sample MUST NOT advance the smoothing filter.
- **FR-004**: With mains present, load off, and battery installed in the normal voltage band, band and `battery_pct` MUST NOT exhibit spurious transitions to `absent`, `charged`, 0%, or 100% during a 30-minute soak when physical voltage is stable (±50 mV at J3).

**Discharge monitoring (replaces 001 FR-043–045 health semantics)**

- **FR-005**: With `mode=battery` and `load=on`, the firmware MUST track a discharge session: `vbat_start_mv`, `vbat_end_mv`, `duration_sec`, `t_to_low_sec` (time until `batt=low` while under load), and `slope_mv_per_min` (rolling 5-minute window under load).
- **FR-006**: Sessions MUST NOT start during boot grace, with starting band `absent` or `critical`, or with load off.
- **FR-007**: A session is valid only if duration ≥10 s under load with `vbat_start_mv` > 0.
- **FR-008**: On valid session completion, the firmware MUST trigger an immediate LoRa uplink with `discharge_session_end` set (telemetry contract v1.3).
- **FR-009**: The firmware MUST NOT compute SOH percentage, maintain a discharge baseline, classify `health` as good/degraded/replace, or write health session rings to flash page `0x0801F000` (schema `BHS1` retired by this feature).

**Diagnostics UART (delta — see [uart-diagnostics.md](./contracts/uart-diagnostics.md))**

- **FR-010**: Product UART lines MUST NOT include `health=` or `soh=` fields.
- **FR-011**: Product UART MUST expose discharge session fields: `sess_dur`, `t_low`, `slope`, `vbat_start`, `vbat_end` (zero when idle).
- **FR-012**: Existing coherence rules from 001 FR-031 (LED vs band vs load) remain mandatory.

**LoRa telemetry v1.3 (delta — see [telemetry-lora-v13.md](./contracts/telemetry-lora-v13.md))**

- **FR-013**: On-air frame size MUST remain 5 bytes (checksum + 4-byte payload); radio parameters unchanged from 001.
- **FR-014**: In mains-present mode, byte 3 MUST encode `mains_rail` as in v1.1/v1.2.
- **FR-015**: In battery-emergency mode, byte 3 MUST encode `vbat_encoded` per the v1.3 contract (replaces `battery_soh_pct` from v1.2).
- **FR-016**: Status flag bit 7 MUST be named `discharge_session_end` (replaces `health_session`); set to 1 only on uplinks triggered by valid session completion.
- **FR-017**: Byte 2 `battery_pct` encoding (5.4 V → 0%, 6.7 V → 100%) remains unchanged.

**Non-regression (from 001)**

- **FR-018**: Supervision loop order, non-blocking LoRa, and emergency safety rules from 001 FR-037–FR-042 and FR-048 remain in force.
- **FR-019**: Host decode script `scripts/decode-gateway-line.py` MUST be updated to show `vbat_mv` decoded from `vbat_encoded` when `mode_battery=1`.

### Key Entities

- **Validated battery sample**: A single ADC-derived millivolt reading within the plausible J3 range; input to filtering and classification.
- **Filtered battery voltage**: Smoothed voltage used for band, percentage, UART `vbat_mv`, and `vbat_encoded`.
- **Discharge session**: A contiguous interval of battery-emergency mode with load on, producing duration, slope, time-to-low, and start/end voltages.
- **Telemetry snapshot v1.3**: Four-byte logical payload with dual byte-3 encoding (mains rail vs encoded VBAT) and discharge-session-end flag.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: During a 30-minute mains soak with battery installed, zero spurious transitions to `batt=absent` or `battery_pct=0` when multimeter voltage stays in the normal band.
- **SC-002**: Gateway `pct` and local `battery_pct` agree within ±5 percentage points in stable operation.
- **SC-003**: After a bench discharge test with load on ≥10 minutes, at least one uplink is received with `discharge_session_end=1` and decoded `vbat_mv` within ±8 mV of multimeter at that instant.
- **SC-004**: No product UART line in release profile contains `health=` or `soh=`.
- **SC-005**: Multimeter vs UART `vbat_mv` within ±10% on heartbeat lines during bench calibration.

## Assumptions

- The backend owns long-term battery health policy, SOH baselines, and good/degraded/replace classification.
- Payload on-air stays 4 logical bytes; gateways that only relay Base64 remain compatible for bytes 0–2.
- GPIO pinout, ADC divider topology, and band thresholds from 001 (`battery_band` voltage limits) are unchanged; this feature only sanitizes invalid samples.
- Removal of flash `BHS1` is acceptable; no migration of historical on-device sessions is required.
- Bench validation of `vbat_encoded` linearization uses the same filtered voltage fed to `battery_pct`.

## Out of Scope

- Extended LoRa payloads (>4 bytes) for full session dump on-air.
- Backend algorithms for health scoring (defined by backend team).
- Changes to emergency auto-on, button behavior, or mains detection thresholds.
- MQTT topics or backend API schema (backend consumes gateway decode output).

## Contract References

| Document | Purpose |
|----------|---------|
| [contracts/telemetry-lora-v13.md](./contracts/telemetry-lora-v13.md) | Byte 3 dual encoding, flag bit 7, migration from v1.2 |
| [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md) | Product line format without health/SOH; session fields |
| [001 contracts](../001-emergency-luminaire-firmware/contracts/) | Baseline radio, mains rail, and coherence rules |
