# Implementation Plan: Emergency Luminaire Firmware

**Branch**: `main` | **Date**: 2026-06-25 | **Spec**: [spec.md](./spec.md)

**Variant**: **Dual mode** (AC-active + battery-emergency) — restored 2026-06-25 (Phase 12).

**Input**: Feature specification from `specs/001-emergency-luminaire-firmware/spec.md`

## Summary

Firmware for the Diponto **dp-lumen** emergency luminaire on **RA-08H** (ASR6601):
operating-mode state machine (`AcActive` / `BatteryEmergency`),
sensing for mains and battery, GPIO control of lamps and indicator LEDs, button
handling with debounce, UART field diagnostics. Replaces legacy ESP-IDF scaffold.

**Implementation scope (current phase):** User Story 1 (P1) + User Story 2 (P2) +
UART diagnostics (FR-021) **+ User Story 3 (P3) LoRa P2P telemetry** (FR-017–FR-020)
**+ User Story 4 (P4) Panic port from `ra08h-panic`** (FR-022–FR-027)
**+ flashing tooling** (devcontainer + status-bar Build/Flash/Monitor buttons).

**P3 LoRa (now active):** raw **LoRa P2P** uplink, wire-compatible with the
`ra08h-dp-comm` gateway. Payload = `product_id` (provisional `4`), AC present,
battery %, load state. Radio params and on-air framing in
[`contracts/telemetry-lora.md`](./contracts/telemetry-lora.md). No downlink (FR-020).

**Tooling:** `.devcontainer` (image `ra08h-env`, Tremo SDK at `/sdk`) and
`julynx.project-actions` status-bar buttons (Build/Clean/Flash/Monitor) driving
`make` / `make flash` in `sdk/ra08h-dp-lumen`, mirrored in `.vscode/tasks.json`.
Monitor uses 115200 baud (dp-lumen diag UART), not the reference's 9600.

**P4 Panic (planned):** additive port from `git@github.com:diponto/ra08h-panic.git`
(reference in `vendor/ra08h-panic/`). Long-press `btn.power` (≥ 3 s) in battery mode;
`status_flags` bit2 on existing 3-byte LoRa payload; TX priority over heartbeat.
`sm_luminaria` behavior unchanged. See [research.md](./research.md) §8 and
[vendor/ra08h-panic/PORT_MAP.md](../../vendor/ra08h-panic/PORT_MAP.md).

**Nomenclatura do código (2026-06-25):** identificadores C em português — ver
[nomenclatura-codigo.md](./nomenclatura-codigo.md). Tarefas e notas históricas podem
citar nomes em inglês.

## Technical Context

**Language/Version**: C11 (ASR6601 SDK / GCC ARM embedded)

**Primary Dependencies**: Tremo / ASR6601 SDK (RA-08H), built via Makefile +
`common.mk` (`TREMO_SDK_PATH`, default `/sdk` in devcontainer); LoRa stack from
the SDK (`lora/system`, `lora/system/crypto`, `lora/radio/sx126x`, `lora/driver`)
for P3 P2P uplink

**Storage**: Flash page `0x0801F000` — `battery_health_store` schema `BHS1` (Phase 18)

**Testing**: Pure-C unit tests for domain (`faixa_bateria`, `politica_botao`,
`sm_luminaria`) and `protocol/codec_telemetria` + bench validation per
[quickstart.md](./quickstart.md); LoRa radio excluded from host tests via
`DP_LUMEN_PLATFORM_STUB`

**Target Platform**: RA-08H (ASR6601), hardware `hw-dp-lumen/04. Projeto` KiCad v0.0.1

**Project Type**: Embedded firmware (single MCU)

**Performance Goals**: Mains-to-battery transition ≤ 1 s (SC-002); IO11 mains poll
**1 s** (FR-036); app loop **50 ms** for debounce/LoRa; telemetry on change ≤ 60 s
(SC-005); heartbeat 15 min (FR-019)

**Constraints**: Fixed GPIO per constitution; analog charger not controlled by FW;
LoRa is uplink-only P2P (no downlink, FR-020); secrets never in repo

**Scale/Scope**: US1 + US2 + UART diag + P3 LoRa P2P uplink + **US4 panic port** + flashing tooling

**Reference firmware (read-only)**: `vendor/ra08h-panic/` — clone `diponto/ra08h-panic`
for parity validation before implement.

### ADC threshold reference (10k/1k dividers, Vref = 3.3 V, 12-bit)

Formula: `V_adc = V_in / 11`, `counts = V_adc × 4095 / 3.3`

| Signal | V_in | V_adc | counts (nom.) |
|---|---|---|---|
| VBAT charged | 6.7 V | 0.609 V | 756 |
| VBAT low | 5.8 V | 0.527 V | 654 |
| VBAT critical | 5.4 V | 0.491 V | 609 |
| +12V mains | 12.0 V | 1.091 V | 1353 |
| Mains enter (+11V) | 11.0 V | 1.000 V | 1241 |
| Mains exit (+9.9V) | 9.9 V | 0.900 V | 1117 |

Calibrate on hardware during `/speckit-implement`; see [research.md](./research.md).

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Verify compliance with `.specify/memory/constitution.md` (v2.4.0 **dual mode**):

- [x] **Hardware contracts**: GPIO mapping RA-08H U6 unchanged; ADC dividers per schematic
- [x] **Constitution v2.2.0**: deep sleep removed — done Phase 9
- [x] **Constitution v2.4.0**: battery emergency restored — **done Phase 12**
- [x] **Mode separation**: `btn.test` momentary with AC; `btn.power` toggle in battery
- [x] **Strict behavior**: indicators in both modes; auto-on on grid loss
- [x] **Load switching**: LED1/LED2 via `SPOTLIGHT.EN` (IO14) only
- [x] **Charger**: firmware does not control analog charger
- [x] **Architecture**: domain/protocol pure; radio isolated in `connectivity`
- [x] **LoRa scope**: P3 now active as **uplink-only LoRa P2P** (no downlink, FR-020);
      RF params + framing are a documented contract ([telemetry-lora.md](./contracts/telemetry-lora.md))
- [x] **RF switch pins (new)**: `GPIOD_11` / `GPIOA_10` are RA-08H module-internal
      antenna-switch controls inherited from the `ra08h-dp-comm` reference; no conflict
      with constitution app GPIO; confirm vs schematic on hardware (justified in research.md)
- [x] **Build gate**: RA-08H / ASR6601 Tremo SDK (`make`); host stub + unit tests
- [x] **Hardware validation**: quickstart.md covers ADC, buttons, load, modes, and
      LoRa uplink reception on the `ra08h-dp-comm` gateway
- [ ] **Panic (US4)**: **deferred (AC-only)** — no battery mode for long-press gesture

## Project Structure

### Documentation (this feature)

```text
specs/001-emergency-luminaire-firmware/
├── plan.md
├── research.md
├── data-model.md
├── quickstart.md
├── nomenclatura-codigo.md
├── contracts/
│   ├── uart-diagnostics.md
│   └── telemetry-lora.md   # + status_flags bit2 panic_active (US4)
└── tasks.md              # Phase 2 — /speckit-tasks
```

### Source Code (repository root)

```text
components/
├── domain/
│   ├── sm_luminaria.c / sm_luminaria.h
│   ├── faixa_bateria.c / faixa_bateria.h     # + pct_bateria_de_mv()
│   ├── politica_botao.c / politica_botao.h
│   ├── telemetria.c / telemetria.h           # instantâneo + detecção de mudança (puro)
│   ├── panic_sm.c / panic_sm.h             # NEW (US4): panic state machine
│   └── panic_policy.c / panic_policy.h     # NEW (US4): long-press gesture
├── protocol/
│   └── codec_telemetria.c / codec_telemetria.h   # telemetria_codificar + checksum + crypt
├── connectivity/
│   └── radio_lora.c / radio_lora.h         # SX126x P2P TX (device only)
├── drivers/
│   ├── placa_gpio.c / placa_gpio.h
│   ├── placa_adc.c / placa_adc.h
│   ├── pinos_placa.h
│   └── antirruido.c / antirruido.h
├── platform/
│   └── ra08h/              # plataforma_init, tick, UART
└── diag/
    ├── diag_uart.c / diag_uart.h
    └── diag_loop.c / diag_loop.h
main/
└── main.c
tests/
└── unit/
    ├── test_faixa_bateria.c
    ├── test_politica_botao.c
    ├── test_sm_luminaria.c
    ├── test_codec_telemetria.c
    └── test_placa_adc_filtro_rede.c

# Tooling / build
.devcontainer/devcontainer.json            # NEW: image ra08h-env, SDK at /sdk
.vscode/.project-actions.json              # NEW: Build/Clean/Flash/Monitor buttons
.vscode/tasks.json                         # mirrored tasks + host stub tasks
sdk/ra08h-dp-lumen/Makefile                # extend: connectivity/protocol + LoRa SDK
```

**Structure Decision**: Clean Architecture layers per constitution V. `connectivity/`
(radio) and `protocol/` (pure codec) added for P3. Domain stays radio-free; codec is
host-tested. Device firmware builds with the Tremo SDK Makefile at
`sdk/ra08h-dp-lumen/`; host `CMakeLists.txt` builds domain + protocol + unit tests
only (radio excluded via `DP_LUMEN_PLATFORM_STUB`).

## Implementation Phases

| Phase | Deliverable | Status |
|---|---|---|
| 1 — Foundation | RA-08H toolchain, GPIO/ADC drivers, UART | Done |
| 2 — P1+P2 | State machine, buttons, LEDs (deep sleep **removed** in Phase 7) | Done (sleep removal pending) |
| 3 — Tooling | `.devcontainer`, Project Actions buttons, tasks.json | Planned |
| 4 — P3 LoRa | `telemetria`, `codec_telemetria`, `radio_lora` P2P TX, Makefile/LoRa-SDK wiring, main-loop integration | Done |
| 5 — P4 Panic | `panic_sm`, `panic_policy`, telemetry bit2, lora TX arbiter, UART diag, host tests | Planned |
| 6 — Strict behavior (v2.1.0) | `btn.test` momentary refactor, `led.load` both modes, `btn_test_held` input, UART/telemetry alignment, unit tests | Done |
| 7 — No deep sleep | Remove `DeepSleepProtection`, `platform_sleep` from app path; critical band forces load OFF; constitution v2.2.0 | **Done** |
| 8 — AC-only | Remove `BatteryEmergency`; `AcIdle` on grid loss; UART `mode=ac|idle`; constitution v2.3.0 | **Done** |
| 9 — Supervisory loop | Non-blocking 50 ms loop; LoRa deferred from boot; QS-19 liveness; ADC mux fix documented §14 | **Done** |
| 12 — Emergency restore | Restore `BatteryEmergency`; auto-on; power toggle; UART `mode=battery`; constitution v2.4.0 | **Done** |
| 13 — Mains-loss fix | ADC filter rail=0 → absent; status LED off; LoRa guard on transition; QS-20 | **Done** |

## Phase 14 — Improvement Backlog (2026-06-25, planning review)

Analysis of code vs spec/constitution after bench sessions (UART freeze, LED validation,
LoRa brownout). Prioritized for `/speckit-tasks` — **scheduled as Phase 14 in tasks.md**.

| ID | Priority | Area | Improvement | Status |
|---|---|---|---|---|
| I-01 | P0 | Reliability | **UART non-blocking TX** — cap FIFO wait, drop on full (`platform_uart.c`) | **Done** T106 |
| I-02 | P0 | Reliability | **Rate-limit product UART** — emit on band/mode/LED change only, not every mV | **Done** T107 |
| I-03 | P0 | Bench | **Complete QS-03–QS-20 hardware matrix** in `implementation-notes.md` | **Template** T108; fill T116–T120 |
| I-04 | P1 | Contract | **Align UART output** with `contracts/uart-diagnostics.md` (EN) | **Done** T109 |
| I-05 | P1 | LoRa | **PSU validation → restore 22 dBm** per `telemetry-lora.md`; document bench PSU requirement | **Doc** T114; bench T120 |
| I-06 | P1 | LoRa | **Mark T044–T054 done** in `tasks.md`; close Phase 7 checklist drift | **Done** T113 |
| I-07 | P1 | Diagnostics | **Consolidate diag layers** — gate `diag_trace` behind `#ifdef DP_LUMEN_TRACE` or boot flag | **Done** T110 |
| I-08 | P1 | ADC | **Calibrate mains thresholds** (10.0/9.0 V vs plan 11.0/9.9 V) per QS-16 multimeter | Pending T119 |
| I-09 | P1 | ADC | **Remove dead `BOARD_ADC_BATTERY_WAKE_MV`** or document why kept | **Done** T111 |
| I-10 | P2 | Architecture | **Decide nomenclature policy** — keep EN (current) or execute `nomenclatura-codigo.md` PT rename | **EN canonical** T115 |
| I-11 | P2 | US4 | **Panic port** (`panic_sm`, `panic_policy`, bit2, TX arbiter) per Phase 8 tasks T056–T065 | Deferred T124 |
| I-12 | P2 | Watchdog | **MCU watchdog** (IWDG) + reset-reason log at boot | Deferred T121 |
| I-13 | P2 | Tests | **CI host tests** — `ctest` in devcontainer; fix `platform_tick` `usleep` warning | Partial T112; CI T122 |
| I-14 | P2 | Repo hygiene | **Retire ESP-IDF scaffold** (`sdkconfig.defaults`, README esp32 sections) | Deferred T123 |
| I-15 | P3 | Telemetry | **LoRa TX priority queue** (panic > change > heartbeat) before US4 | With T124 |
| I-16 | P3 | Power | **Separate filtered vs raw VBAT** in telemetry budget (document in spec) | **Done** T114 / `main.c` |
| I-17 | P3 | Tooling | **Vendor panic offline** — commit `vendor/ra08h-panic/PORT_MAP.md` or submodule | Deferred T124 |

**Next slice**: T116–T120 (bench on real hardware).

## Phase 9 — Supervisory loop / anti-freeze (planned 2026-06-25)

**Trigger**: Bench report — LED stuck, UART frozen after first line, buttons dead,
AC removal does not update outputs.

**Root cause (hypothesis, [research.md](./research.md) §15)**:

- Critical path (ADC/SM/GPIO/UART) coupled with LoRa boot TX or IRQ starvation.
- `telemetry_service(..., force=true)` before `while (1)` in [main/main.c](../../main/main.c).
- Outputs frozen = last `sm_luminaria_aplicar_saidas` never refreshed.

**Design**:

```text
while (1) {
  tick 50ms
  ADC → antirruido → sm_luminaria_atualizar → aplicar_saidas → diag_uart_poll   // MUST always run
  radio_lora_processar → servico_telemetria (non-blocking)                      // best-effort last
}
```

- Remove pre-loop forced LoRa TX (FR-039).
- Document Tremo ADC mux fix (§14) — already patched in `plataforma_init.c`; validate on bench.
- QS-19: 30 s serial capture, AC on/off, btn.test held.

**Code targets** (`/speckit-implement` T084+):

- [main/main.c](../../main/main.c) — reorder loop, defer boot TX
- [components/connectivity/radio_lora.c](../../components/connectivity/radio_lora.c) — ensure no blocking wait
- [components/diag/diag_uart.c](../../components/diag/diag_uart.c) — optional `loop_ok` counter
- [components/platform/ra08h/plataforma_init.c](../../components/platform/ra08h/plataforma_init.c) — ADC mux (done)

## Phase 8 — AC-only (2026-06-25, done)

**Trigger**: Product decision — firmware uses **only AC mode** (no battery emergency).

**Design** ([research.md](./research.md) §13, [spec.md](./spec.md)):

- `AcActive` (`AC_DETECT`=1): existing mains rules (US2).
- `AcIdle` (`AC_DETECT`=0): lamps OFF, indicators OFF, buttons ignored; telemetry continues.
- Remove FR-004 auto-on, FR-009 `btn.power` toggle, US4 panic.
- UART: `mode=ac` / `mode=idle` (replaces `mains` / `battery`).

**Code targets** (`/speckit-implement` Phase 10 / T075+):

- `components/domain/luminaire_sm.c` / `.h`
- `components/domain/button_policy.c` / `.h`
- `components/diag/uart_diag.c`
- `tests/unit/test_luminaire_sm.c`, `test_button_policy.c`
- `specs/.../quickstart.md` QS-03, QS-04, QS-06, QS-07, QS-08

## Phase 7 — Remove deep sleep (2026-06-25, done)

**Trigger**: Product decision — hibernation at VBAT ≤ 5.4 V not required.

**Design** ([research.md](./research.md) §12, [spec.md](./spec.md) FR-014/FR-015):

- Two operating modes only: `MainsPresent`, `BatteryEmergency`.
- `Critical` band: force `load` OFF; inhibit `btn.power` load toggle; panic inhibited.
- MCU stays awake; UART heartbeat and LoRa telemetry continue.
- Constitution v2.2.0 removes "except deep sleep" / "all indicators OFF in deep sleep".

**Code targets** (implement via `/speckit-implement`):

- `components/domain/luminaire_sm.c` / `.h`
- `components/domain/button_policy.c` / `.h`
- `main/main.c`
- `components/diag/uart_diag.c`
- `components/platform/ra08h/platform_sleep.c` (orphan or delete if unused)
- `tests/unit/test_luminaire_sm.c`

## Strict-behavior code conflicts (Phase 6 — resolved 2026-06-25)

Implemented in `/speckit-implement`:

- [components/domain/sm_luminaria.h](../../components/domain/sm_luminaria.h): `botao_teste_mantido`
  level input; `test_session` removed.
- [components/domain/sm_luminaria.c](../../components/domain/sm_luminaria.c): momentary test
  via `aplicar_teste_momentaneo`; `led_carga` from charged band in any mode.
- [components/drivers/antirruido.c](../../components/drivers/antirruido.c): `antirruido_pressionado()`.
- [main/main.c](../../main/main.c): power edge + test held level wiring.
- [tests/unit/test_sm_luminaria.c](../../tests/unit/test_sm_luminaria.c): QS-02 momentary,
  QS-06 charged in battery mode, mains return clears load.

## Phase 16 — Phantom VBAT / QS-13 calibration (2026-06-25)

**Trigger**: Open J3 reads ~6 V (phantom) → false `normal`/`charged`; FR-029/FR-030.

**Design** ([research.md](./research.md) §19):

- `battery_band_classify()` with `mains_present`; coupled window 6000–7200 mV → `absent`.
- `battery_pct_classify()` returns 0 for coupled absent.
- Bench matrix in `implementation-notes.md`; refine constants after QS-13/QS-16.

**Backlog I-18**: Phantom VBAT calibration — coupled absent thresholds; hardware presence
(J3) deferred to PCB revision.

**Backlog I-19 / I-20**: See [`hardware-battery-presence.md`](./hardware-battery-presence.md) —
charge shunt (v0.0.2), QS-21 sag bench — **deferred** (no near-term PCB revision).

**Code targets**:

- [components/domain/battery_band.c](../../components/domain/battery_band.c)
- [components/domain/luminaire_sm.c](../../components/domain/luminaire_sm.c)
- [components/domain/telemetry.c](../../components/domain/telemetry.c)
- [tests/unit/test_battery_band.c](../../tests/unit/test_battery_band.c)
- [tests/unit/test_luminaire_sm.c](../../tests/unit/test_luminaire_sm.c)

## Phase 17 — Post-power stability / IWDG + boot grace (2026-06-25)

**Trigger**: `reset_reason=iwdg` after power-on; brief lamp flash then reboot loop.

**Design** ([research.md](./research.md) §21):

- **D1**: Defer `platform_watchdog_init()` until before main loop; feed WDT during init.
- **D2**: `LUMINAIRE_BOOT_GRACE_TICKS` (100) — `SPOTLIGHT` OFF 5 s post-reset; FR-012c.
- **D4**: `platform_adc_read()` feeds WDT during EOC busy-wait.

**Deferred**: QS-21, I-19, I-20 (hardware sag/shunt) — firmware-only stability slice.

**Code targets**:

- [main/main.c](../../main/main.c) — WDT init timing + feed points
- [components/platform/ra08h/platform_watchdog.c](../../components/platform/ra08h/platform_watchdog.c)
- [components/platform/ra08h/platform_init.c](../../components/platform/ra08h/platform_init.c)
- [components/domain/luminaire_sm.c](../../components/domain/luminaire_sm.c)
- [tests/unit/test_luminaire_sm.c](../../tests/unit/test_luminaire_sm.c)

**Bench**: QS-22 — 5 min post-power, tabulate `reset_reason` / `load` / `stage` / `vbat_mv`.

## Phase 18 — Battery health via discharge time (2026-06-25)

**Trigger**: Cannot assess pack health on AC (phantom VBAT); fleet needs SOH from real discharge.

**Design** ([research.md](./research.md) §22):

- Passive discharge sessions (`mode=battery` + `load=on`)
- Metrics: `t_to_low_sec`, `slope_mv_per_min`, `soh_pct` vs baseline
- Flash store `0x0801F000`, schema `BHS1` v1
- LoRa: byte 3 = `soh_pct` in battery mode; bit 7 = session-end uplink

**Code targets**:

- [components/domain/battery_discharge_health.c](../../components/domain/battery_discharge_health.c)
- [components/storage/battery_health_store.c](../../components/storage/battery_health_store.c)
- [components/platform/ra08h/platform_flash_store.c](../../components/platform/ra08h/platform_flash_store.c)
- [main/main.c](../../main/main.c)
- [tests/unit/test_battery_discharge_health.c](../../tests/unit/test_battery_discharge_health.c)

**Bench**: QS-24 — controlled discharge, validate `health`/`soh`/`t_low`.

## Phase 19 — Operational reliability / memory / zero reset (2026-06-25)

**Trigger**: `reset_reason=iwdg` at first LoRa TX (~60 s post-boot); user requires soak
stability and memory budget without unplanned resets.

**Design** ([research.md](./research.md) §23):

- **D1**: `LORA_IRQHandler` + `RTC_IRQHandler` in `tremo_it.c` (FR-050).
- **D2**: Fork `sx1262-board.c` — bounded BUSY/SPI + WDT feed (FR-051).
- **D3**: IWDG reload `0xFFF` (~32 s); feed matrix in loop/flash/lora/adc (FR-049, FR-052).
- **D4**: Build profiles `release` (default) vs `bench` (FR-053).
- **D5**: `HardFault_Handler` → diagnostic reset; `platform_watchdog_feed` bounded (FR-055).
- **D6**: CI size gate `text ≤ 30 KB`, `bss ≤ 5 KB` (SC-015).

**Code targets**:

- [sdk/ra08h-dp-lumen/src/tremo_it.c](../../sdk/ra08h-dp-lumen/src/tremo_it.c)
- [components/connectivity/sx1262-board.c](../../components/connectivity/sx1262-board.c)
- [components/connectivity/lora_radio.c](../../components/connectivity/lora_radio.c)
- [components/platform/ra08h/platform_watchdog.c](../../components/platform/ra08h/platform_watchdog.c)
- [components/diag/diag_config.h](../../components/diag/diag_config.h)
- [sdk/ra08h-dp-lumen/Makefile](../../sdk/ra08h-dp-lumen/Makefile)
- [scripts/check-firmware-size.sh](../../scripts/check-firmware-size.sh)

**Bench**: QS-25 (30 min soak × 3), QS-26 (size gate).

## Complexity Tracking

| Violation | Why Needed | Simpler Alternative Rejected Because |
|---|---|---|
| AC-only (Phase 8) | Temporary simplification — **reverted Phase 12** | — |
| Battery emergency (Phase 12) | Product requirement — auto-on + power toggle | AC-only rejected |
| Supervisory loop (Phase 9) | Bench freeze — LoRa must not block GPIO/ADC/UART | Synchronous boot TX rejected |
| Tremo ADC mux (§14) | CHAN_1/2 inverted vs KiCad ADC_IN0/1 on bench | GPIO pin swap rejected |
| `btn.test` momentary | Product decision v2.1.0 | Toggle/latch rejected for maintenance test |
| `led.*` in both modes (v2.4.0) | Emergency luminaire — indicators active in battery | AC-only gating rejected (Phase 12) |
| RF antenna-switch GPIO (`GPIOD_11`, `GPIOA_10`) not in constitution GPIO table | Required for LoRa TX on RA-08H module | Documented in research.md |
| `product_id = 4` hard-coded | FR-017 provisional | Full provisioning out of scope |
| `crypt` (bitwise NOT) | Gateway wire compatibility | Real encryption out of scope |
| Remove deep sleep (Phase 7) | Product decision | Stop3 hibernation rejected |
