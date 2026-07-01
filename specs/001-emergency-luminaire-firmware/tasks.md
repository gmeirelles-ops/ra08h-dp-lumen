# Tasks: Emergency Luminaire Firmware

**Input**: Design documents from `specs/001-emergency-luminaire-firmware/`

**Prerequisites**: [plan.md](./plan.md), [spec.md](./spec.md), [research.md](./research.md), [data-model.md](./data-model.md), [contracts/](./contracts/), [quickstart.md](./quickstart.md)

**Implementation scope**: User Story 1 (P1) + User Story 2 (P2) + UART diagnostics (done) + flashing tooling (Phase 6) + User Story 3 (P3) LoRa P2P telemetry (Phase 7) + **User Story 4 (P4) Panic port from ra08h-panic (Phase 8)**.

**Organization**: Tasks grouped by user story for independent implementation and testing.

> **Nomenclatura (2026-06-25)**: o código C usa identificadores em português. Tarefas
> abaixo citam caminhos/nomes históricos em inglês onde aplicável — ver
> [nomenclatura-codigo.md](./nomenclatura-codigo.md) para o mapeamento atual.

## Format: `[ID] [P?] [Story?] Description`

- **[P]**: Can run in parallel (different files, no dependencies on incomplete tasks)
- **[Story]**: US1 or US2 — user story phase tasks only
- Every implementation task includes an exact file path

## Path Conventions

```text
components/domain/          # sm_luminaria, faixa_bateria, politica_botao, telemetria
components/drivers/           # placa_gpio, placa_adc, antirruido, pinos_placa
components/platform/ra08h/  # plataforma_init, tick, UART
components/diag/            # diag_uart, diag_loop
components/protocol/        # codec_telemetria
components/connectivity/    # radio_lora
main/main.c
tests/unit/
```

## Dependencies

```text
Phase 1 (Setup)
    └── Phase 2 (Foundational) — blocks all user stories
            └── Phase 3 (US1 — MVP)
                    └── Phase 4 (US2)
                            └── Phase 5 (Polish)
Phase 6 (Tooling) — independent of P3; can land anytime after Setup
Phase 7 (P3 LoRa) — depends on Foundational + US1/US2 state machine
Phase 8 (P4 Panic) — depends on Phase 7 (LoRa TX path) + reference clone in vendor/ra08h-panic
```

US2 extends `luminaire_sm.c` built in US1; US1 is independently testable after Foundational (QS-03–QS-07).

## Parallel Execution Examples

```bash
# After T003 — foundational drivers/domain headers in parallel:
T006 board_gpio.h  ||  T008 board_adc.h  ||  T010 debounce.c  ||  T011 battery_band.c

# After T019 — US1 tests while wiring GPIO outputs:
T026 test_luminaire_sm.c  ||  T024 GPIO apply in luminaire_sm integration

# US2 — extend tests after state machine rules land:
T033 test_luminaire_sm.c (mains cases)  ||  T035 uart_diag.c enhancements
```

## Implementation Strategy

1. Complete **Phase 1–2** before any user story work (RA-08H toolchain + drivers + pure domain).
2. **MVP = Phase 3 (US1)** — emergency battery operation delivers core safety value.
3. Add **Phase 4 (US2)** for mains mode, test button, and charge indicators.
4. **Phase 5** polish and hardware validation notes.
5. **Phase 6** flashing tooling (devcontainer + status-bar buttons) — independent.
6. **Phase 7** P3 LoRa P2P telemetry — pure codec first (host-tested), then radio
   transport, main-loop integration, and Makefile/LoRa-SDK wiring.
7. **Phase 8** P4 Panic port — clone `ra08h-panic`, domain `panic_sm`/`panic_policy`,
   telemetry bit2, LoRa TX arbiter, UART diag, host tests, hardware QS-10–QS-12.

---

## Phase 1: Setup (Shared Infrastructure)

**Purpose**: Project structure and RA-08H build scaffold (replace ESP-IDF legacy).

- [x] T001 Create directory tree `components/domain/`, `components/drivers/`, `components/platform/ra08h/`, `components/diag/`, and `tests/unit/` per plan.md
- [x] T002 Replace root `CMakeLists.txt` for RA-08H ASR6601 SDK build (remove `IDF_PATH` / ESP-IDF `project.cmake`)
- [x] T003 Add `components/CMakeLists.txt` registering domain, drivers, platform, and diag subdirectories
- [x] T004 [P] Update `main/CMakeLists.txt` and replace `main/main.c` with RA-08H application skeleton (init + tick loop placeholder)
- [x] T005 [P] Document `RA08H_SDK_PATH` build prerequisite in `README.md` (no local secrets or absolute paths committed)

---

## Phase 2: Foundational (Blocking Prerequisites)

**Purpose**: GPIO, ADC, debounce, pure domain helpers, platform tick, UART diag shell, and host unit-test harness. **No user story work until this phase is complete.**

- [x] T006 [P] Define RA-08H pin map and GPIO enums in `components/drivers/board_gpio.h` (constitution GPIO table)
- [x] T007 [P] Implement `components/drivers/board_gpio.c` — init, read `btn.power`/`btn.test`, write `led.status`/`led.battery`/`led.load`, `SPOTLIGHT.EN`
- [x] T008 [P] Define ADC thresholds and mV conversion constants in `components/drivers/board_adc.h` per research.md
- [x] T009 Implement `components/drivers/board_adc.c` — 8-sample average, `board_adc_read_vbat_mv()`, `board_adc_mains_present()` with 200 ms hysteresis
- [x] T010 [P] Implement `components/drivers/debounce.c` and `components/drivers/debounce.h` — 50 ms debounce, active-low buttons
- [x] T011 [P] Implement `components/domain/battery_band.c` and `components/domain/battery_band.h` — pure `battery_band_from_mv()` with 5.9 V leave-low hysteresis
- [x] T012 [P] Implement `components/domain/button_policy.c` and `components/domain/button_policy.h` — FR-008 through FR-011 ignore/accept rules
- [x] T013 Implement `components/platform/ra08h/platform_init.c`, `platform_tick.c`, and headers — 50 ms periodic tick, UART 115200 8N1 on J2
- [x] T014 [P] Implement `components/diag/uart_diag.c` and `components/diag/uart_diag.h` per contracts/uart-diagnostics.md log format
- [x] T015 [P] Add host unit-test runner under `tests/unit/CMakeLists.txt` (or `tests/unit/Makefile`) linking domain sources without hardware
- [x] T016 [P] Add `tests/unit/test_battery_band.c` covering Charged/Normal/Low/Critical thresholds
- [x] T017 [P] Add `tests/unit/test_button_policy.c` covering mains vs battery button ignore rules
- [x] T018 Run RA-08H SDK build from repo root and confirm compile succeeds with foundational stubs

**Checkpoint**: Foundation ready — US1 implementation can begin.

---

## Phase 3: User Story 1 — Operação de emergência na bateria (Priority: P1)

**Goal**: On grid loss, lamps auto-on; `btn.power` toggles load; low-battery indicators;
critical band (VBAT ≤ 5.4 V) forces load OFF — **no deep sleep** (Phase 9).

**Independent Test**: quickstart.md QS-03, QS-04, QS-05, QS-07 (bench); domain tests QS-03–05, QS-07 scenarios.

### Implementation

- [x] T019 [US1] Define `luminaire_state_t`, `luminaire_inputs_t`, and API in `components/domain/luminaire_sm.h` per data-model.md
- [x] T020 [US1] Implement `MainsPresent` → `BatteryEmergency` transition with auto LAMP ON in `components/domain/luminaire_sm.c` (FR-004)
- [x] T021 [US1] Implement `btn.power` load toggle in battery mode in `components/domain/luminaire_sm.c` using button_policy
- [x] T022 [US1] Implement `led.battery` and battery band indicators for Low/Critical in `components/domain/luminaire_sm.c`
- [x] T023 [US1] ~~DeepSleepProtection~~ — **superseded by T066–T074** (Phase 9); was implemented, to be removed
- [x] T024 [US1] Apply lamp and indicator GPIO outputs from `luminaire_state_t` in `components/domain/luminaire_sm.c` via board_gpio
- [x] T025 [US1] Wire `main/main.c` 50 ms loop: ADC → debounce → `luminaire_sm_tick()` → GPIO + uart_diag
- [x] T026 [P] [US1] Add `tests/unit/test_luminaire_sm.c` for QS-03, QS-04, QS-05, QS-07 domain scenarios
- [x] T027 [US1] Run RA-08H build after US1 and record pass/fail in implementation notes
- [x] T028 [US1] Document pending hardware validation for QS-03 through QS-07 in feature implementation summary

---

## Phase 4: User Story 2 — Operação com rede presente (Priority: P2)

**Goal**: Mains idle (lamps off, `led.status` on), `btn.test` lamp toggle, `led.load` when charged, ignore `btn.power`, TestSession on mains return.

**Independent Test**: quickstart.md QS-01, QS-02, QS-06.

### Implementation

- [x] T029 [US2] Implement `MainsPresent` rules — lamps default OFF, `led.status` ON in `components/domain/luminaire_sm.c` (FR-003, FR-005)
- [x] T030 [US2] Implement `btn.test` toggle and `TestSession` state in `components/domain/luminaire_sm.c` (US2 scenario 6)
- [x] T031 [US2] Implement `led.load` only when mains present and VBAT ≥ 6.7 V in `components/domain/luminaire_sm.c` (FR-007)
- [x] T032 [US2] Implement battery→mains transition — lamps OFF unless TestSession active in `components/domain/luminaire_sm.c`
- [x] T033 [P] [US2] Extend `tests/unit/test_luminaire_sm.c` with QS-01, QS-02, QS-06 scenarios
- [x] T034 [US2] Run RA-08H build after US2 and confirm compile/link success
- [x] T035 [US2] Emit UART diag lines on mode change and ignored-button events in `components/diag/uart_diag.c` (FR-021)

---

## Phase 5: Polish and Cross-Cutting Concerns

**Purpose**: Documentation alignment, review, and field-validation handoff.

- [x] T036 Cross-check `specs/001-emergency-luminaire-firmware/quickstart.md` scenarios QS-01–QS-08 against implemented firmware behavior
- [x] T037 Review `git diff` for constitution compliance — GPIO map unchanged, no LoRa secrets in repo
- [x] T038 Report remaining risks: ADC bench calibration, constitution v2.1.0 alignment, hardware flash validation (requires explicit user authorization)

---

## Phase 6: Flashing Tooling (parity with ra08h-dp-comm)

**Purpose**: One-click Build/Flash/Monitor like the `ra08h-dp-comm` workflow. Independent of P3 (can be done first).

- [x] T039 Add `.devcontainer/devcontainer.json` (image `ra08h-env`, `--privileged`, `-v /dev:/dev`, SDK at `/sdk`, recommend extensions `julynx.project-actions` + `llvm-vs-code-extensions.vscode-clangd`)
- [x] T040 [P] Add `.vscode/.project-actions.json` with buttons 🔨 Build, 🧹 Clean, 🚀 Flash, 📺 Monitor via `scripts/ra08h-action.sh`
- [x] T041 [P] Update `.vscode/tasks.json` — mirrored Build/Clean/Flash/Monitor tasks + host-stub cmake/ctest tasks
- [x] T042 [P] Set `project-actions.configFileName = ".vscode/.project-actions.json"` in `.vscode/settings.json`
- [x] T043 Verify `make` / `make clean` / `make flash` via `sdk/ra08h-dp-lumen/Makefile` + `scripts/ra08h-action.sh`; document BOOT/RST in `README.md`

---

## Phase 7: User Story 3 — LoRa P2P Telemetry (Priority: P3)

**Goal**: Uplink-only LoRa P2P, wire-compatible with the `ra08h-dp-comm` gateway. Payload `[product_id=4][status_flags][battery_pct]`; triggers on change + 15 min heartbeat; no downlink; telemetry continues in `critical` band.

**Independent Test**: quickstart.md QS-09 (gateway reception) + host codec unit tests.

**Contract**: [contracts/telemetry-lora.md](./contracts/telemetry-lora.md) — radio params + on-air framing are authoritative.

### Implementation

- [x] T044 [P] [US3] Add pure `battery_pct_from_mv()` to `components/domain/battery_band.c`/`.h` (linear 5.4 V=0 %, 6.7 V=100 %, clamp 0..100)
- [x] T045 [US3] Add `components/domain/telemetry.c`/`.h` — `telemetry_snapshot_t {product_id, ac_present, load_on, battery_pct}`, build from `luminaire_state_t`, plus `telemetry_changed()` (mode/band/load/mains) helper (pure, no radio headers)
- [x] T046 [US3] Add `components/protocol/telemetry_codec.c`/`.h` — `telemetry_encode()`, `checksum_calc()` (two's complement), `crypt()` (bitwise NOT) producing the 4-byte frame; copy semantics verbatim from the gateway
- [x] T047 [P] [US3] Add `components/protocol/CMakeLists.txt` and register `protocol` in `components/CMakeLists.txt` (host-buildable, no radio)
- [x] T048 [US3] Add `components/connectivity/lora_radio.c`/`.h` + `lora_config.h` (mirror reference RF-switch pins `GPIOD_11`/`GPIOA_10`): `lora_radio_init()` (Radio.Init, SetTxConfig, SetChannel 915e6), `lora_radio_send()`, `lora_radio_process()` (`Radio.IrqProcess()`); guard the whole TU with `#ifndef DP_LUMEN_PLATFORM_STUB`; **do not** `NVIC_SystemReset` on TxDone/timeout
- [x] T049 [US3] Enable LoRa + GPIOA/GPIOD peripheral clocks needed by the SX126x board driver in `components/platform/ra08h/platform_init.c` (per reference `main.c`)
- [x] T050 [US3] Integrate in `main/main.c` 50 ms loop: build snapshot → on change or 15 min heartbeat call `lora_radio_send()`; call `lora_radio_process()` each tick
- [x] T051 [US3] Extend `sdk/ra08h-dp-lumen/Makefile`: add `components/connectivity` + `components/protocol` sources/includes; add LoRa SDK sources (`lora/system`, `lora/system/crypto`, `lora/radio/sx126x`, `lora/driver`) + include paths; add `-DUSE_MODEM_LORA -DREGION_CN470`; link `libcrypto.a`
- [x] T052 [P] [US3] Add `tests/unit/test_telemetry_codec.c` — assert encode + checksum + crypt produce the exact 4-byte frame the gateway decodes; add battery_pct boundary cases; register in `tests/unit/CMakeLists.txt`
- [x] T053 [US3] Run device build (`make`) and host build/tests (`ctest`); record pass/fail in implementation notes
- [x] T054 [US3] Document pending hardware validation for QS-09 (gateway reception, on-change/heartbeat timing, RF-switch correctness) in the feature implementation summary

---

## Phase 8: User Story 4 — Panic port from ra08h-panic (Priority: P4)

**Goal**: Additive panic alert via long-press `btn.power` (≥ 3 s) in battery mode; `status_flags`
bit2 on existing LoRa payload; 30 s repeat; auto-clear 5 min; no change to US1/US2 lamp rules.

**Independent Test**: quickstart.md QS-10, QS-11, QS-12 + host `test_panic_sm.c`.

**Reference**: `vendor/ra08h-panic/` ([PORT_MAP.md](../../vendor/ra08h-panic/PORT_MAP.md));
validate gesture/payload against clone before marking done.

**Contract**: [contracts/telemetry-lora.md](./contracts/telemetry-lora.md) — bit2 `panic_active`.

### Implementation

- [x] T055 [US4] Clone `git@github.com:diponto/ra08h-panic.git` into `vendor/ra08h-panic/`; complete PORT_MAP checklist; update research.md §8 if reference differs from provisional decisions
- [ ] T056 [P] [US4] Add `components/domain/panic_sm.h` and `panic_sm.c` — `PanicIdle`/`PanicActive`/`PanicCooldown`, auto-clear 5 min, read-only `luminaire_state_t` context
- [ ] T057 [P] [US4] Add `components/domain/panic_policy.h` and `panic_policy.c` — long-press ≥ 3000 ms on `btn.power` in `BatteryEmergency`; short-press does not trigger panic; inhibited on mains and `critical` band
- [ ] T058 [US4] Extend `components/domain/telemetry.c`/`.h` — add `panic_active` to `telemetry_snapshot_t` and change detection (panic edge triggers on-change TX)
- [ ] T059 [US4] Extend `components/protocol/telemetry_codec.c` — set `status_flags` bit2 from `panic_active`; update `tests/unit/test_telemetry_codec.c`
- [ ] T060 [US4] Add TX priority queue in `components/connectivity/lora_radio.c` — panic immediate/repeat (30 s) > telemetry on-change > 15 min heartbeat
- [ ] T061 [US4] Integrate in `main/main.c` — after `luminaire_sm_tick`, call `panic_policy_tick` + panic LoRa service; do not modify `luminaire_sm` rules
- [ ] T062 [US4] Extend `components/diag/uart_diag.c` — emit `panic=idle|active|cooldown`; optional `led.status` 1 Hz blink during panic (indicator only, not `SPOTLIGHT.EN`)
- [ ] T063 [P] [US4] Add `tests/unit/test_panic_sm.c` — long-press trigger/cancel, mains inhibit, critical-band inhibit, auto-clear; register in `tests/unit/CMakeLists.txt`
- [ ] T064 [US4] Extend `sdk/ra08h-dp-lumen/Makefile` `DP_LUMEN_SRC` with `panic_sm.c` and `panic_policy.c`
- [ ] T065 [US4] Run device build (`make`) and host tests (`ctest`); document QS-10–QS-12 hardware validation pending in implementation summary

---

## Phase 9: Remove deep sleep (2026-06-25)

**Purpose**: Product decision — eliminate `DeepSleepProtection` / Stop3 hibernation.
Critical band forces load OFF; MCU stays awake. Requires constitution v2.2.0 before implement.

**Independent Test**: quickstart.md QS-07 (revised); `test_luminaire_sm` critical scenarios.

- [x] T066 Run `/speckit-constitution` — v2.2.0: remove deep-sleep LED exceptions
- [x] T067 [P] Remove `OPERATING_MODE_DEEP_SLEEP`, `sleep_requested`, `enter_deep_sleep` from `components/domain/luminaire_sm.c` and `luminaire_sm.h`
- [x] T068 [US1] In `luminaire_sm.c`, when `battery` = `Critical`: force `load` OFF; inhibit `btn.power` load toggle; stay in `BatteryEmergency`
- [x] T069 [P] Replace `deep_sleep` param in `components/domain/button_policy.c`/`.h` with `critical` band check (or inline in luminaire_sm)
- [x] T070 Remove `platform_sleep_*` usage from `main/main.c`; delete or orphan `components/platform/ra08h/platform_sleep.c` if unused
- [x] T071 [P] Update `components/diag/uart_diag.c` — remove `mode=sleep`; map critical to `mode=battery batt=critical`
- [x] T072 [P] Update `tests/unit/test_luminaire_sm.c` — replace `test_qs07_deep_sleep_wake` with critical-band scenarios per QS-07
- [x] T073 Run RA-08H `make` and host unit tests after Phase 9
- [x] T074 Document QS-07 bench validation (UART heartbeat at critical VBAT) in `implementation-notes.md`

---

## Phase 10: AC-only (2026-06-25)

**Purpose**: Remove battery emergency mode; operate only with AC present. US1/US4 deferred.

**Independent Test**: quickstart.md QS-01, QS-02, QS-03, QS-04, QS-05, QS-06, QS-07 (revised).

- [x] T075 Run `/speckit-constitution` — v2.3.0 AC-only (remove battery-only mode)
- [x] T076 Replace `OPERATING_MODE_BATTERY_EMERGENCY` with `OPERATING_MODE_AC_IDLE` in `luminaire_sm.h`; rename `MAINS_PRESENT` → `AC_ACTIVE`
- [x] T077 [US2] Collapse `luminaire_sm.c`: no auto-on on grid loss; `AcIdle` forces load OFF and indicators OFF
- [x] T078 [P] Update `button_policy.c` — `btn.power` always IGNORE; `btn.test` only when `mains_present`
- [x] T079 [P] Update `uart_diag.c` — `mode=ac` / `mode=idle` per [uart-diagnostics.md](./contracts/uart-diagnostics.md)
- [x] T080 [P] Update `tests/unit/test_luminaire_sm.c` — QS-03 idle, remove battery toggle tests; QS-06 AC-gated
- [x] T081 [P] Update `tests/unit/test_button_policy.c` — power always ignored
- [x] T082 Run RA-08H `make` and host unit tests
- [x] T083 Update `implementation-notes.md` with AC-only bench expectations

---

## Phase 11: Supervisory loop / anti-freeze (2026-06-25)

**Purpose**: Continuous 50 ms loop; LoRa must not block ADC/GPIO/UART; fix bench freeze.

**Independent Test**: quickstart.md QS-19.

- [x] T084 Refactor [main/main.c](../../main/main.c): remove pre-loop `telemetry_service(..., true)`; LoRa after GPIO/UART each tick (FR-037–039)
- [x] T085 [P] Verify [lora_radio.c](../../components/connectivity/lora_radio.c) — no blocking wait; `lora_radio_process` safe every 50 ms
- [x] T086 [P] Optional: telemetry pending flag — skip new send while `lora_radio_busy()` without stalling SM
- [x] T087 Document ADC mux fix §14 in [implementation-notes.md](./implementation-notes.md) (bench validation)
- [x] T088 Run RA-08H `make` + host tests after Phase 11
- [x] T089 Bench QS-19: 30 s heartbeat, AC off/on, btn.test — document in implementation-notes

---

## Phase 12: Emergency mode restoration (2026-06-25)

**Purpose**: Revert AC-only; restore US1 battery emergency with auto-on and power toggle.

**Independent Test**: quickstart.md QS-03–QS-06, QS-18, QS-19; `test_luminaire_sm`.

- [x] T090 Run `/speckit-constitution` — v2.4.0 dual mode (restore battery emergency)
- [x] T091 Replace `OPERATING_MODE_AC_IDLE` with `OPERATING_MODE_BATTERY_EMERGENCY` in `luminaire_sm.h`
- [x] T092 [US1] Restore `luminaire_sm.c`: auto-on on grid loss, power toggle, indicators in both modes
- [x] T093 [P] Update `button_policy.c` — power ACCEPT in battery; test only with mains
- [x] T094 [P] Update `uart_diag.c` — `mode=battery` per [uart-diagnostics.md](./contracts/uart-diagnostics.md)
- [x] T095 [P] Update spec, data-model, quickstart, research §16, uart contract
- [x] T096 [P] Update `tests/unit/test_luminaire_sm.c` and `test_button_policy.c` for battery mode
- [x] T097 Run RA-08H `make` and host unit tests
- [x] T098 Document QS-03–06, QS-18, QS-19 bench validation in `implementation-notes.md`

---

## Phase 13: Mains-loss transition / status LED fix (2026-06-25)

**Purpose**: Fix bench freeze when AC removed — `led.status` stuck ON, mode not
transitioning to battery. Root cause: `board_adc` ignores rail &lt; 500 mV (research §17).

**Independent Test**: quickstart.md QS-20; unit test mains filter stub.

- [x] T099 Document research.md §17 + FR-040–042 in spec (done in plan phase)
- [x] T100 Fix `update_mains_filter()` in `board_adc.c` — rail &lt; MIN_VALID → absent
- [x] T101 [P] Add `test_board_adc_mains_filter.c` (stub) — rail 0 clears mains_present
- [x] T102 `main.c` — suppress LoRa telemetry ~2 s after mains 1→0 edge (FR-042)
- [x] T103 [P] Extend `test_luminaire_sm.c` — AC→battery asserts `led_status` false
- [x] T104 Run RA-08H `make` + host unit tests
- [ ] T105 Bench QS-20 + update `implementation-notes.md`

---

## Phase 14: Reliability, contract sync & bench closure (2026-06-25)

**Purpose**: Anti-freeze hardening, align UART contract with firmware, reduce diag spam,
close Phase 7 task drift, prepare hardware validation matrix.

**Independent Test**: quickstart.md QS-19 (no freeze ≥60 s); QS-08 (UART format);
host unit tests pass.

### P0 — Reliability (done in firmware)

- [x] T106 [P] Non-blocking UART TX with FIFO timeout and byte cap in `components/platform/ra08h/platform_uart.c`
- [x] T107 [P] Rate-limit product UART — emit on band/mode/LED/load/btn only in `components/diag/uart_diag.c`
- [x] T108 Add QS-01–QS-20 hardware validation matrix template in `specs/001-emergency-luminaire-firmware/implementation-notes.md`

### P1 — Contract & diagnostics (done)

- [x] T109 Update `specs/001-emergency-luminaire-firmware/contracts/uart-diagnostics.md` to English field names matching `uart_diag.c`
- [x] T110 [P] Gate `components/diag/diag_trace.c` behind `-DDP_LUMEN_TRACE`; document in `sdk/ra08h-dp-lumen/Makefile`
- [x] T111 [P] Remove dead `BOARD_ADC_BATTERY_WAKE_MV` from `components/drivers/board_adc.h`
- [x] T112 [P] Fix host stub `usleep` warning in `components/platform/ra08h/platform_tick.c`
- [x] T113 Mark Phase 7 T044–T054 complete (LoRa implemented; checklist drift closed)
- [x] T114 Document 14 dBm LoRa bench workaround in `contracts/telemetry-lora.md`; LoRa budget uses filtered `battery_mv` in `main/main.c`
- [x] T115 Record English-as-canonical policy in `nomenclatura-codigo.md`

### P1 — Bench (requires hardware)

- [x] T116 Execute QS-19 — monitor ≥60 s, confirm heartbeat without freeze; record in `implementation-notes.md` (partial pass 2026-06-25; re-flash for TRACE-off build)
- [x] T117 [P] Execute QS-08 — capture UART lines, verify against `contracts/uart-diagnostics.md` (pass on captured lines)
- [ ] T118 [P] Execute QS-15 — visual LED/lamp GPIO vs `led=` triple
- [ ] T119 [P] Execute QS-16 — multimeter vs `mains_mv`/`vbat_mv`
- [ ] T120 Execute QS-09 — LoRa frame at gateway; restore 22 dBm in `lora_radio.c` only after PSU OK
- [ ] T105 Bench QS-20 + update `implementation-notes.md`

### P2 — Deferred (future phases)

- [x] T121 [P] MCU IWDG watchdog + reset-reason boot log in `components/platform/ra08h/platform_watchdog.c`
- [x] T122 [P] CI host `ctest` — `scripts/run-host-tests.sh` (CMake + ctest)
- [x] T123 Retire ESP-IDF scaffold — `sdkconfig.defaults` marked legacy; README RA-08H-first
- [ ] T124 US4 panic port — continue Phase 8 T056–T065 after `vendor/ra08h-panic` offline clone

---

## Task Summary

| Phase | Task IDs | Count |
|---|---|---|
| Setup | T001–T005 | 5 |
| Foundational | T006–T018 | 13 |
| US1 (P1) | T019–T028 | 10 |
| US2 (P2) | T029–T035 | 7 |
| Polish | T036–T038 | 3 |
| Tooling | T039–T043 | 5 |
| US3 (P3) LoRa | T044–T054 | 11 |
| US4 (P4) Panic | T055–T065 | 11 |
| Remove deep sleep | T066–T074 | 9 |
| AC-only | T075–T083 | 9 |
| Supervisory loop | T084–T089 | 6 |
| Emergency restore | T090–T098 | 9 |
| Mains-loss fix | T099–T105 | 7 |
| Reliability & bench | T106–T124 | 19 |
| **Total** | T001–T124 | **124** |

**MVP scope**: US1 + US2 + UART + P3 LoRa. **Next bench slice**: T116–T120. US4 panic **deferred** (T124).

---

## Phase 15: LoRa payload v1.1 (LEDs + mains_rail) — 2026-06-25

**Goal**: 4-byte payload with LED flags and encoded +12V rail; gateway decode guide.

**Independent Test**: QS-09 + `test_telemetry_codec` (5-byte on-air frame).

- [x] T125 [US3] Update `contracts/telemetry-lora.md` and `contracts/gateway-decode-v11.md`
- [x] T126 [US3] Update `spec.md` FR-017/FR-018 and `research.md` §18
- [x] T127 [US3] Extend `telemetry_snapshot_t`, `telemetry_trigger_t`, `telemetry_codec` (4-byte payload)
- [x] T128 [US3] Wire `main.c` — pass `mains_mv` to telemetry build/triggers/service
- [x] T129 [P] [US3] Update `tests/unit/test_telemetry_codec.c` and `quickstart.md` QS-09
- [ ] T130 [US3] Bench QS-09 with updated `ra08h-dp-comm` gateway (hardware)

## Phase 16: Phantom VBAT / coupled absent (2026-06-25)

**Goal**: FR-029/FR-030 — classify open-J3 phantom as `absent` with mains present.

- [x] T131 [P] [US6] `research.md` §19 — `COUPLED_ABSENT` window and bench matrix
- [x] T132 [US6] Update `spec.md` FR-029/FR-030 and assumptions
- [x] T133 [US6] `battery_band_classify()` + `battery_pct_classify()` with `mains_present`
- [x] T134 [P] [US6] Host tests — phantom 6000 mV + mains → `absent`
- [x] T135 [P] [US6] `implementation-notes.md` phantom matrix template; `quickstart.md` QS-13
- [ ] T136 [US6] Bench revalidate QS-13, QS-06, QS-09 after flash (hardware)

## Phase 17: Post-power stability / IWDG + boot grace (2026-06-25)

**Goal**: Eliminate intermittent `iwdg` resets and lamp flash on power-on (firmware only).

- [x] T137 [P] [US1] Defer `platform_watchdog_init()` + feed during init (`main.c`)
- [x] T138 [US1] `LUMINAIRE_BOOT_GRACE_TICKS` — load OFF 5 s post-reset (`luminaire_sm.c`)
- [x] T139 [P] `platform_adc_read()` WDT feed on EOC spin (`platform_init.c`)
- [x] T140 [P] Host tests — boot grace blocks load; auto-on after grace (`test_luminaire_sm.c`)
- [x] T141 [P] Docs — research §21, FR-012c, QS-22; defer QS-21/I-19/I-20
- [ ] T142 [US1] Bench QS-22: 5 min AC on, zero/rare `iwdg`/`bor` (hardware)

## Phase 18: Battery health via discharge (2026-06-25)

**Goal**: Fleet SOH from passive discharge sessions + flash persistence.

- [x] T143 [P] [US3] `research.md` §22 — discharge metrics, flash API, thresholds
- [x] T144 [US3] `battery_discharge_health.c` — session, slope, SOH, classify
- [x] T145 [P] [US3] `battery_health_store` + `platform_flash_store` (BHS1 v1)
- [x] T146 [US3] Integrate loop + LoRa session-end + UART health fields
- [x] T147 [P] [US3] Contracts + spec FR-043–047; LoRa byte 3 battery SOH
- [x] T148 [P] Host tests `test_battery_discharge_health.c`
- [ ] T149 [US3] Bench QS-24 discharge matrix (`implementation-notes.md`)

## Phase 19: Operational reliability / memory / zero reset (2026-06-25)

**Goal**: FR-049–055 — no unplanned IWDG/bor in 30 min soak; release memory budget; LoRa IRQ.

### Documentation

- [x] T150 Amend `spec.md` US7 + FR-049–055 + SC-014–016
- [x] T151 `research.md` §23 + update §21 IRQ/timeout
- [x] T152 `quickstart.md` QS-25 + QS-26

### Reliability implementation

- [x] T153 [P] WDT feed matrix in `implementation-notes.md`
- [x] T154 IRQ in `tremo_it.c` + FR-050 comment
- [x] T155 [P] Bounded `platform_watchdog_feed()` (IWDG SR spin limit)
- [x] T156 `HardFault_Handler` diagnostic reset
- [x] T157 Host test — `lora_radio_busy` clears after 3 s (stub)

### Memory and build

- [x] T158 [P] `release`/`bench` profiles — `diag_config.h` + Makefile
- [x] T159 `scripts/check-firmware-size.sh` CI gate
- [x] T160 [P] `.map` audit — top text/bss; no SDK trim (gain < 1 KB)

### Alignment

- [ ] T161 Coupled-absent LED oscillation on AC (hardware-dependent)
- [x] T162 Bench log `lora_tx=fail` when send fails (profile bench)

### Validation

- [ ] T163 Bench QS-25 — 30 min × 3 (hardware)
- [x] T164 CI QS-26 after release build
- [x] T165 `implementation-notes.md` Phase 19 section

