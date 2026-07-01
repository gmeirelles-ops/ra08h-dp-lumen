# Specification Quality Checklist: Emergency Luminaire Firmware

**Purpose**: Validate specification completeness and quality before proceeding to planning
**Created**: 2026-06-24
**Feature**: [spec.md](../spec.md)

## Content Quality

- [x] No implementation details (languages, frameworks, APIs)
- [x] Focused on user value and business needs
- [x] Written for non-technical stakeholders
- [x] All mandatory sections completed

## Requirement Completeness

- [x] No [NEEDS CLARIFICATION] markers remain
- [x] Requirements are testable and unambiguous
- [x] Success criteria are measurable
- [x] Success criteria are technology-agnostic (no implementation details)
- [x] All acceptance scenarios are defined
- [x] Edge cases are identified
- [x] Scope is clearly bounded
- [x] Dependencies and assumptions identified

## Feature Readiness

- [x] All functional requirements have clear acceptance criteria
- [x] User scenarios cover primary flows
- [x] Feature meets measurable outcomes defined in Success Criteria
- [x] No implementation details leak into specification

## Validation Notes

**Iteration 1** (2026-06-24): All items pass.

- Logical I/O names (`AC_DETECT`, `btn.test`, etc.) reflect the product interface
  defined by stakeholders; hardware mapping is deferred to Assumptions and planning.
- Success criteria use bancada/test counts and time bounds without SDK or pin names.
- LoRa telemetry scope and excluded remote commands are explicit in FR-020 and
  Out of Scope.
- Constitution v2.0.0 divergences (auto-on in battery mode, led.load in battery mode,
  LoRa telemetry) documented in Assumptions for `/speckit-plan` follow-up.

**Iteration 2** (2026-06-25): Strict LED/button behavior — all items still pass.

- `btn.test` redefined from toggle to **momentary** (load ON only while held);
  captured in FR-008, US2 scenario 4, strict matrix, SC-003 and QS-02.
- `led.load` (charged) and `led.battery` (low) now apply in **both** modes
  (FR-006, FR-007, strict matrix, QS-06); `led.status` remains mains-only (FR-005).
- Added strict LED/button matrix as normative source of truth; new FR-012a/FR-012b
  for `SPOTLIGHT.EN` default and battery-mode auto-on.
- Battery-mode battery LED decision confirmed with user: ON only when low/critical.
- Constitution amended to **v2.1.0** (momentary test + indicator LEDs in both
  modes); downstream code conflicts recorded in spec Assumptions and plan.md.
- Future error-LED sequences captured as out-of-scope Future note (no detailed
  requirements yet) — does not block readiness.

**Iteration 3** (2026-06-25): Sensor/GPIO bench coherence (US6) — all items pass.

- US6 covers AC+battery absent, GPIO↔UART coherence, and extended bench diagnostics.
- FR-028–FR-033 added (sensor absent band, UART mV fields, coherence, boot timing);
  numbered after existing FR-027 to avoid collision with LoRa/panic FRs.
- SC-009–SC-012 measurable without SDK/pin names; reference quickstart QS-13–QS-16.
- Edge cases for J3 open, contradictory UART, and manual RST documented.
- Assumptions clarify J1 vs USB power and bench calibration of `absent` thresholds.
- No implementation details in spec body (mV field names are diagnostic contract,
  not code structure).

**Iteration 4** (2026-06-25): ADC pin swap bench correction — all items pass.

- US6 scenario 7 and FR-034: `mains_mv`/`vbat_mv` must correlate with +12V rail and
  J3 respectively; J1 AC voltage not read directly.
- Bench evidence documented in Assumptions and conflict register (IO11=VBAT, IO8=+12V).
- research.md §10 and quickstart QS-17 added.
- Driver fix in `board_pins.h` — electrical function over KiCad index order.

**Iteration 5** (2026-06-25): ADC thresholds and unified sample API — all items pass.

- FR-035: single `board_adc_sample` API; no channel swap in application layer.
- Mains enter 10 V / exit 9 V; absent-high 8.5 V documented in research §9–§10.
- quickstart QS-17 updated with post-fix UART expectation and QS-15 fallback.
- `SPOTLIGHT.EN` (IO14) verified independent of indicator LEDs in firmware; hardware
  `SPOTLIGHT.GND` coupling is bench-only (research §9 GPIO validation).

**Iteration 6** (2026-06-25): Phase 19 operational reliability (US7) — all items pass.

- US7 covers 30 min soak without unplanned reset, LoRa TX after boot suppress, and
  supervisory loop liveness during radio operations.
- FR-049–FR-055 added (IWDG policy, IRQ vectors, bounded waits, flash feeds, build
  profiles, LoRa TX timeout, reset_reason logging).
- SC-014–SC-016 measurable via QS-25/QS-26 without leaking implementation into
  success criteria body beyond FR cross-refs.
- Phase 19 defers US4 panic, PCB shunt/sag (I-19/I-20), and formal “zero bugs” —
  replaced by QS matrix + host tests + soak gate.

## Notes

- Ready for hardware re-validation: QS-17 after re-flash with calibrated thresholds.
- Constitution GPIO table may need revision after KiCad netlist reconciliation.
