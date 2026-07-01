# Implementation Plan: Stabilize VBAT and Discharge Monitoring

**Branch**: `002-battery-adc-discharge-monitor` | **Date**: 2026-06-29 | **Spec**: [spec.md](./spec.md)

**Input**: Feature specification from `specs/002-battery-adc-discharge-monitor/spec.md`

**Supersedes (partial)**: [001 plan Phase 18](../001-emergency-luminaire-firmware/plan.md) — on-device health (`battery_discharge_health`, `battery_health_store`, LoRa SOH byte 3).

## Summary

Fix unstable battery voltage sensing that causes spurious `batt`/`battery_pct` flapping in UART and LoRa, then refactor discharge tracking to expose **raw session observables** only — removing on-device health/SOH judgment and flash `BHS1`. Telemetry evolves to **v1.3**: byte 3 in battery mode carries `vbat_encoded`; bit 7 marks `discharge_session_end`.

**Implementation order**: (1) ADC validation + safe calibration → (2) remove health/SOH/flash → (3) UART session fields → (4) LoRa v1.3 + decode script → (5) bench soak validation.

## Technical Context

**Language/Version**: C11 (ASR6601 SDK / GCC ARM embedded)

**Primary Dependencies**: Tremo / ASR6601 SDK (RA-08H); existing dp-lumen components from 001 (`board_adc`, `battery_band`, `luminaire_sm`, `lora_radio`, `telemetry_codec`)

**Storage**: Flash page `0x0801F000` / schema `BHS1` **retired** — no on-device health persistence

**Testing**: Host unit tests (`ctest`) for ADC outlier rejection, discharge monitor (no SOH), telemetry v1.3 encode/decode; 30 min mains soak + discharge bench per [quickstart.md](./quickstart.md)

**Target Platform**: RA-08H (ASR6601), hardware `hw-dp-lumen/04. Projeto` KiCad v0.0.1

**Project Type**: Embedded firmware (incremental on 001)

**Performance Goals**: Supervision loop remains 50 ms; ADC battery sample every tick; mains poll 1 s (unchanged from 001 FR-036)

**Constraints**: 4-byte LoRa payload unchanged; GPIO/divider/band thresholds unchanged; emergency safety rules from 001 preserved

**Scale/Scope**: Three user stories (VBAT stable, discharge monitor, LoRa v1.3); touches `platform`, `drivers`, `domain`, `diag`, `protocol`, `main`, host decode script

### Bench evidence (root cause)

Monitor logs (2026-06-29): DBG heartbeat `vbat_mv≈5863` stable while product `mode=` lines show `vbat_mv` spikes (2531069, 180689 mV) and `batt` flapping `normal`↔`absent`↔`charged`. Gateway `pct` follows: 40→0→36→0→100. Cause: `platform_adc_counts_to_input_mv` divides by calibration gain without upper clamp; invalid gain amplifies noise; EWMA in `board_adc` spreads glitches into `battery_mv` used for band/telemetry.

## Constitution Check

*GATE: Must pass before Phase 0 research. Re-check after Phase 1 design.*

Verify compliance with `.specify/memory/constitution.md` (v2.4.0):

- [x] **Hardware contracts**: GPIO mapping, ADC dividers, connector pinout unchanged — only sample validation added
- [x] **Mode separation**: No change to btn.test / btn.power / auto-on rules
- [x] **Load switching**: SPOTLIGHT.EN only; critical band rules unchanged
- [x] **Charger**: firmware does not control analog charger
- [x] **Architecture**: domain stays SDK-free; ADC fixes in `platform` + `drivers`
- [x] **LoRa scope**: 4-byte uplink extended semantically (v1.3) — authorized in spec 002 with migration table
- [x] **Build gate**: RA-08H Tremo SDK `make` in `sdk/ra08h-dp-lumen`
- [x] **Hardware validation**: quickstart.md QS-002-01 through QS-002-06 cover soak, discharge, LoRa decode

**Post-design re-check**: All gates pass. Flash `BHS1` removal justified — backend owns health; spec 002 FR-009.

## Project Structure

### Documentation (this feature)

```text
specs/002-battery-adc-discharge-monitor/
├── plan.md              # This file
├── research.md          # Phase 0
├── data-model.md        # Phase 1
├── quickstart.md        # Phase 1 validation
├── contracts/
│   ├── telemetry-lora-v13.md
│   └── uart-diagnostics.md
├── checklists/requirements.md
└── tasks.md             # Phase 2 — /speckit-tasks
```

### Source Code (repository root)

```text
components/
├── platform/ra08h/
│   └── platform_init.c          # ADC clamp + calibration guard
├── drivers/
│   └── board_adc.c              # Outlier reject before EWMA
├── domain/
│   ├── battery_discharge_monitor.c / .h   # rename from battery_discharge_health
│   ├── telemetry.c / telemetry.h            # v1.3 snapshot fields
│   └── battery_band.c                       # unchanged thresholds
├── protocol/
│   └── telemetry_codec.c        # vbat_encoded, discharge_session_end
├── diag/
│   └── uart_diag.c              # session fields; remove health/soh
├── storage/
│   └── battery_health_store.c   # REMOVE from build
└── connectivity/
    └── lora_radio.c             # unchanged TX path
main/
└── main.c                       # wire monitor; drop health store init
scripts/
└── decode-gateway-line.py       # vbat_encoded decode
tests/unit/
├── test_board_adc_battery_outlier.c   # NEW
├── test_battery_discharge_monitor.c   # refactor from health tests
└── test_telemetry_codec.c             # v1.3 cases
```

**Structure Decision**: Incremental edit on 001 Clean Architecture layers. Rename `battery_discharge_health` → `battery_discharge_monitor` (strip classify/SOH/baseline). Remove `battery_health_store` from CMake and `main`.

## Complexity Tracking

| Change | Why Needed | Simpler Alternative Rejected Because |
|--------|------------|-------------------------------------|
| LoRa byte 3 semantics v1.2→v1.3 | Backend needs voltage when `battery_pct` lies; session-end marker | Extended payload rejected — gateway relay unchanged |
| Retire flash BHS1 | Backend owns health history | Keeping ring adds wear + duplicate logic |
| Dual path raw vs filtered VBAT | DBG uses raw for bring-up; product uses filtered | Single path would hide ADC bugs or propagate glitches |

## Phase 0 — Research

See [research.md](./research.md). All Technical Context items resolved; no NEEDS CLARIFICATION.

## Phase 1 — Design

| Artifact | Path |
|----------|------|
| Data model | [data-model.md](./data-model.md) |
| LoRa contract v1.3 | [contracts/telemetry-lora-v13.md](./contracts/telemetry-lora-v13.md) |
| UART contract | [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md) |
| Bench validation | [quickstart.md](./quickstart.md) |

## Implementation Phases (for `/speckit-tasks`)

| Phase | Deliverable | Key files |
|-------|-------------|-----------|
| **A — ADC stability** | Validated samples + safe calibration + EWMA hold on reject | `platform_init.c`, `board_adc.c`, unit test |
| **B — Discharge monitor** | Rename module; remove health/SOH/baseline; keep session metrics | `battery_discharge_monitor.*`, `main.c` |
| **C — Retire BHS1** | Remove flash store from build and boot | `battery_health_store.*`, `CMakeLists.txt` |
| **D — UART** | Session fields; drop health/soh | `uart_diag.c`, contract |
| **E — LoRa v1.3** | `vbat_encoded`, `discharge_session_end` | `telemetry_codec.c`, `telemetry.c`, `main.c` |
| **F — Host decode** | Gateway script shows `vbat_mv` in battery mode | `decode-gateway-line.py` |
| **G — Bench** | QS-002-01 soak 30 min; QS-002-04 discharge + LoRa | `implementation-notes.md` (optional) |

## Constitution Check (post-design)

- [x] Hardware contracts stable
- [x] Safety/mode separation unchanged
- [x] Diagnosability improved (session fields; stable vbat_mv)
- [x] Spec-first: contracts and data model precede `/speckit-implement`
