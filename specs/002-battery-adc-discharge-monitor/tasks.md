# Tasks: Stabilize VBAT and Discharge Monitoring

**Input**: Design documents from `specs/002-battery-adc-discharge-monitor/`

**Prerequisites**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/](./contracts/), [quickstart.md](./quickstart.md)

**Implementation scope**: User Story 1 (P1) stable VBAT + User Story 2 (P1) discharge monitor without on-device health + User Story 3 (P2) LoRa telemetry v1.3.

**Organization**: Tasks grouped by user story for independent implementation and testing.

## Format: `[ID] [P?] [Story?] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: US1, US2, or US3 — user story phase tasks only
- Every implementation task includes an exact file path

## Path Conventions

```text
components/platform/ra08h/   # platform_init.c — ADC clamp + calibration guard
components/drivers/          # board_adc.c — outlier reject before EWMA
components/domain/           # battery_discharge_monitor, telemetry
components/protocol/         # telemetry_codec.c — v1.3 encode
components/diag/             # uart_diag.c — session fields
components/storage/          # battery_health_store.c — REMOVE from build
main/main.c
sdk/ra08h-dp-lumen/Makefile
scripts/decode-gateway-line.py
tests/unit/
specs/002-battery-adc-discharge-monitor/
```

## Dependencies

```text
Phase 1 (Setup) T001–T003
    └── Phase 2 (Foundational) T004 — blocks US1–US3
            └── Phase 3 (US1 — MVP) T005–T011
                    └── Phase 4 (US2) T012–T020
                            └── Phase 5 (US3) T021–T026
                                    └── Phase 6 (Polish) T027–T030
```

US2 depends on US1 (session metrics use filtered `battery_mv`). US3 depends on US2 (`discharge_session_end` pulse from monitor).

## Parallel Execution Examples

```bash
# After T004 — US1 test vs platform work:
T005 tests/unit/test_board_adc_battery_outlier.c  ||  T006 components/platform/ra08h/platform_init.c

# US2 rename in parallel:
T012 battery_discharge_monitor.c  ||  T013 battery_discharge_monitor.h

# US3 codec vs telemetry header:
T021 components/protocol/telemetry_codec.c  ||  T022 components/domain/telemetry.h

# US3 host decode vs unit test (after T024):
T025 scripts/decode-gateway-line.py  ||  T024 tests/unit/test_telemetry_codec.c
```

## Implementation Strategy

1. Complete **Phase 1–2** (constants + codec API declarations).
2. **MVP = Phase 3 (US1)** — fixes `pct`/`batt` flapping (T001–T011).
3. Add **Phase 4 (US2)** — raw discharge session on UART; retire BHS1/health.
4. Add **Phase 5 (US3)** — LoRa v1.3 `vbat_encoded` + gateway decode.
5. **Phase 6** — docs, soak evidence, task checklist closure.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Feature context and shared constants for ADC validation and telemetry v1.3.

- [x] T001 Verify active feature in `.specify/feature.json` points to `specs/002-battery-adc-discharge-monitor` and skim contracts in `specs/002-battery-adc-discharge-monitor/contracts/`
- [x] T002 [P] Add `BOARD_ADC_BATTERY_VALID_MIN_MV` (4500) and `BOARD_ADC_BATTERY_VALID_MAX_MV` (9000) to `components/drivers/board_adc.h` per `specs/002-battery-adc-discharge-monitor/research.md` §2
- [x] T003 [P] Add `TELEMETRY_VBAT_ENCODED_BASE_MV` (5400) and `TELEMETRY_VBAT_ENCODED_STEP_MV` (8) to `components/domain/telemetry.h` per `specs/002-battery-adc-discharge-monitor/contracts/telemetry-lora-v13.md`

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: Codec API and flag names for v1.3 before user story work.

**⚠️ CRITICAL**: No user story implementation until T004 is complete.

- [x] T004 Declare `telemetry_encode_vbat_encoded(uint32_t battery_mv)` in `components/protocol/telemetry_codec.h` and rename `TELEMETRY_FLAG_HEALTH_SESSION` → `TELEMETRY_FLAG_DISCHARGE_SESSION_END` in `components/protocol/telemetry_codec.h` (update all references in `components/protocol/telemetry_codec.c` and tests)

**Checkpoint**: Constants and codec API ready — US1 may start.

---

## Phase 3: User Story 1 — Stable VBAT (Priority: P1) 🎯 MVP

**Goal**: Reject invalid ADC samples; stable `batt`, `battery_pct`, and UART `vbat_mv`.

**Independent Test**: `specs/002-battery-adc-discharge-monitor/quickstart.md` QS-002-01, QS-002-02; SC-001, SC-002, SC-005.

### Implementation for User Story 1

- [x] T005 [P] [US1] Add `tests/unit/test_board_adc_battery_outlier.c` — outlier rejected, EWMA holds last good (stub ADC)
- [x] T006 [US1] Implement ADC calibration guard (`gain`/`dco` sanity) and pin-voltage upper clamp in `components/platform/ra08h/platform_init.c`
- [x] T007 [US1] Reject per-sample mV outside valid range before EWMA; hold `s_bateria_filtrada_mv` on all-reject burst in `components/drivers/board_adc.c`
- [x] T008 [US1] Register `test_board_adc_battery_outlier` in `tests/unit/CMakeLists.txt`
- [x] T009 [US1] Run host tests: `cmake -B build -S . && cmake --build build && ctest --test-dir build --output-on-failure`
- [x] T010 [US1] Build device firmware: `cd sdk/ra08h-dp-lumen && make`
- [ ] T011 [US1] **hardware-validation** — QS-002-01: 30 min mains soak; log zero spurious `batt=absent` / `pct=0` (document in `specs/002-battery-adc-discharge-monitor/implementation-notes.md` if created)

**Checkpoint**: US1 complete — gateway `pct` stable when multimeter stable.

---

## Phase 4: User Story 2 — Discharge Monitor, No On-Device Health (Priority: P1)

**Goal**: Raw discharge session metrics on UART; remove SOH, health classification, and flash `BHS1`.

**Independent Test**: QS-002-03, QS-002-06; SC-004.

### Implementation for User Story 2

- [x] T012 [P] [US2] Rename `components/domain/battery_discharge_health.c` → `battery_discharge_monitor.c` and `.h`; update public API names (`battery_discharge_monitor_*`)
- [x] T013 [P] [US2] Remove `battery_health_t`, `soh_pct`, `battery_discharge_health_classify`, `battery_discharge_health_soh_from_session`, and baseline logic from `components/domain/battery_discharge_monitor.c` and `.h`; keep session FSM per `specs/002-battery-adc-discharge-monitor/data-model.md`
- [x] T014 [US2] Remove `battery_health_store.c` from `components/storage/CMakeLists.txt` and `components/domain/CMakeLists.txt`; remove from `sdk/ra08h-dp-lumen/Makefile` source list
- [x] T015 [US2] Refactor `main/main.c` — drop `battery_health_store_*` init/append; wire `battery_discharge_monitor_tick`; replace `s_force_health_uplink` with `s_force_session_uplink` on valid session end
- [x] T016 [US2] Update `components/diag/uart_diag.c` and `components/diag/uart_diag.h` — remove `health`/`soh`; add `sess_dur`, `t_low`, `slope`, `vbat_start`, `vbat_end` per `specs/002-battery-adc-discharge-monitor/contracts/uart-diagnostics.md`
- [x] T017 [US2] Rename/refactor `tests/unit/test_battery_discharge_health.c` → `test_battery_discharge_monitor.c`; remove SOH/baseline assertions; update `tests/unit/CMakeLists.txt`
- [x] T018 [US2] Remove `s_battery_soh_pct` and health view fields from `main/main.c` telemetry path
- [x] T019 [US2] Run `ctest` and `make` in `sdk/ra08h-dp-lumen` after US2 refactor
- [ ] T020 [US2] **hardware-validation** — QS-002-03: discharge session UART fields; confirm no `health=`/`soh=` on product lines

**Checkpoint**: US2 complete — session dump on UART; no flash health writes.

---

## Phase 5: User Story 3 — LoRa Telemetry v1.3 (Priority: P2)

**Goal**: Byte 3 = `vbat_encoded` in battery mode; bit 7 = `discharge_session_end`.

**Independent Test**: QS-002-04, QS-002-05; SC-003.

### Implementation for User Story 3

- [x] T021 [P] [US3] Implement `telemetry_encode_vbat_encoded()` in `components/protocol/telemetry_codec.c`; encode byte 3 with `vbat_encoded` when `mode_battery` (replace `battery_soh_pct`)
- [x] T022 [P] [US3] Update `components/domain/telemetry.h` and `components/domain/telemetry.c` — replace `battery_soh_pct`/`health_session_end` with `discharge_session_end`; build snapshot from filtered `battery_mv`
- [x] T023 [US3] Wire session-end uplink in `main/main.c` `telemetry_service()` using monitor `session_ended` pulse
- [x] T024 [US3] Add v1.3 encode cases to `tests/unit/test_telemetry_codec.c` (battery mode byte 3, `discharge_session_end` bit)
- [x] T025 [P] [US3] Update `scripts/decode-gateway-line.py` — decode `vbat_mv` from byte 3 when `mode_bat=1`; show `discharge_session_end` flag
- [ ] T026 [US3] **hardware-validation** — QS-002-04/05: gateway decode + mains mode byte-3 regression

**Checkpoint**: US3 complete — backend receives encoded VBAT + session-end marker.

---

## Phase 6: Polish & Cross-Cutting Concerns

**Purpose**: Documentation alignment, bench evidence, regression smoke.

- [x] T027 [P] Add superseded-byte-3 note and link to v1.3 contract in `specs/001-emergency-luminaire-firmware/contracts/telemetry-lora.md`
- [x] T028 [P] Create `specs/002-battery-adc-discharge-monitor/implementation-notes.md` with bench results template (QS-002 soak/discharge tables)
- [ ] T029 Run full quickstart regression per `specs/002-battery-adc-discharge-monitor/quickstart.md` QS-002-01 through QS-002-06 plus brief `specs/001-emergency-luminaire-firmware/quickstart.md` QS-01/QS-03 smoke
- [x] T030 Mark completed tasks `[x]` in `specs/002-battery-adc-discharge-monitor/tasks.md` after `/speckit-implement` validation

---

## Dependencies & Execution Order

### Phase Dependencies

- **Setup (Phase 1)**: No dependencies — start immediately
- **Foundational (Phase 2)**: Depends on Phase 1 — **BLOCKS** all user stories
- **US1 (Phase 3)**: Depends on Phase 2 — **MVP**
- **US2 (Phase 4)**: Depends on US1 (filtered VBAT for sessions)
- **US3 (Phase 5)**: Depends on US2 (session-end pulse)
- **Polish (Phase 6)**: Depends on desired user stories complete

### User Story Dependencies

- **US1 (P1)**: After Phase 2 — no dependency on US2/US3
- **US2 (P1)**: After US1 — independently testable via UART session fields
- **US3 (P2)**: After US2 — independently testable via gateway decode

### Within Each User Story

- Constants before driver/platform changes (US1)
- Domain rename before `main.c` wiring (US2)
- Codec + telemetry header before `main.c` uplink (US3)
- Build + ctest before hardware-validation tasks

### Parallel Opportunities

- T002 and T003 (Setup)
- T005 and T006 after T004 (US1)
- T012 and T013 (US2)
- T021 and T022 (US3)
- T025 parallel with T024 after codec lands
- T027 and T028 (Polish)

---

## Notes

- Supersedes 001 Phase 18 (FR-043–047, BHS1 flash) — see `specs/002-battery-adc-discharge-monitor/spec.md`
- GPIO, divider ratio, and `battery_band` thresholds **unchanged** — only sample sanitization
- Flash `0x0801F000` / `BHS1` retired; no migration required
- Hardware-validation tasks (T011, T020, T026, T029) require real device — mark pending if bench unavailable
- Commit after each phase checkpoint when using git
