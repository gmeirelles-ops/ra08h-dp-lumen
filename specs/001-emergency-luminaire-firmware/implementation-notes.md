# Implementation Notes: 001-emergency-luminaire-firmware

**Date**: 2026-06-25  
**Scope**: US1 + US2 + UART + P3 LoRa — US4 panic deferred

> **Nomenclatura**: código em português — [nomenclatura-codigo.md](./nomenclatura-codigo.md).

## Build results

| Target | Command | Result |
|---|---|---|
| Stub (host gcc) | `cmake -B build -S . && cmake --build build` | **PASS** |
| Unit tests | `ctest --test-dir build` | **PASS** (5/5 após renomeação) |
| RA-08H SDK | `RA08H_SDK_PATH` unset on build host | **SKIPPED** — platform HAL stubs only |

## Hardware validation pending (QS-03–QS-07)

Requires bench with dp-lumen board, adjustable VBAT, mains simulation, and authorized flash:

- **QS-03**: Grid loss → lamps auto-on; `modo=bateria`
- **QS-04**: `btn.power` toggle in battery; ignored with AC
- **QS-05**: `led_bateria` in both modes
- **QS-07**: Critical — load OFF; test momentary only with AC

Domain logic covered by `tests/unit/test_sm_luminaria.c`; ADC scaling and GPIO polarity need bench confirmation.

## Quickstart cross-check (T036)

| Scenario | Domain / stub | Hardware |
|---|---|---|
| QS-01 AC idle | `teste_qs01_rede_ociosa` | Pending |
| QS-02 Test momentary | `teste_qs02_teste_momentaneo_rede` | Pending |
| QS-03 Grid loss | `teste_qs03_queda_rede_auto_liga` | Pending |
| QS-04 Power | `teste_qs04_toggle_power_bateria` | Pending |
| QS-05 Low batt LED | `teste_qs05_led_bateria_baixa` | Pending |
| QS-06 Charged LED | `teste_qs06_led_carregada_ambos_modos` | Pending |
| QS-07 Critical AC | `teste_qs07_critica_com_rede` | Pending bench |
| QS-08 UART | `diag_uart.c` format per contract | Pending serial capture |

## Constitution compliance (T037)

- Constitution v2.4.0 (dual mode)
- `btn.test` momentary with AC; `btn.power` toggle in battery
- `led.*` battery/load in both modes; `led_rede` only with AC

## Strict behavior refactor (2026-06-25)

- `btn.test`: momentary lamp test (held = load ON, release = OFF); `test_session` removed
- `led_carga`: ON when charged in mains **and** battery modes
- `antirruido_pressionado()` added for held-level input
- Device build: `make` in `sdk/ra08h-dp-lumen` **PASS**
- Host tests: `test_sm_luminaria` **PASS** (gcc manual run; cmake unavailable in container)

## US6 sensor/GPIO bench (2026-06-25)

- `FAIXA_BATERIA_AUSENTE`: VBAT < 4.5 V or > 8.5 V (research §9; was 7.2 V)
- Grid loss with absent battery: lamps OFF (no false emergency)
- UART extended: `rede_mv=` / `bateria_mv=` on every line (FR-032)
- ADC calibration per Tremo SDK (gain/dco); discard zero samples
- **ADC pin mapping (research §10)**: IO8=VBAT, IO11=+12V sense (constitution confirmed)
- **`placa_adc_amostrar` API (FR-035)**: unified read path; no swap in `main.c`
- **Mains thresholds**: enter 10000 mV, exit 9000 mV (rail 10.6–11.3 V bench)
- Host tests: `test_faixa_bateria` (7400 mV = charged); `test_sm_luminaria` absent scenarios
- Device build after threshold fix: `make` in `sdk/ra08h-dp-lumen` **PASS** (24092 bytes text)

## Post-fix bench expectation (QS-17)

With AC on J1 and battery ~6.9 V on J3, after re-flash expect:

```text
DP-LUMEN mode=mains mains=1 batt=charged load=off led=100 btn=none mains_mv=~11200 vbat_mv=~6730
```

Physical: **status** LED ON only (green OFF when charged on AC); lamps OFF. If `led=100`
but status LED off → QS-15 (GPIO). `SPOTLIGHT.EN` does not control indicator LEDs.

## Phase 13 — Mains-loss transition fix (2026-06-25)

- `atualizar_filtro_rede`: `trilho_mv < 500 mV` → rede **ausente** (was ignored — root cause §17)
- `main.c`: suppress LoRa telemetry 2 s after `rede_presente` 1→0 (FR-042); **no**
  `vbat_mv` floor for TX (FR-048 — fleet must receive low/critical `battery_pct`).
- Host tests: `test_placa_adc_filtro_rede`, `teste_qs20_led_rede_apaga_em_bateria` **PASS**
- Device build: **PASS** (23756 bytes text)
- **QS-20 bench**: pending re-flash validation

## Phase 12 — Emergency mode restoration (2026-06-25)

- `MODO_OPERACAO_EMERGENCIA_BATERIA` restored (reverts Phase 10 AC-only)
- Grid loss → auto-on load; `btn.power` toggle in battery; `btn.test` ignored in battery
- Indicators `led_bateria` / `led_carga` active in both modes; `led_rede` only in AC
- UART `modo=rede` / `modo=bateria`
- Constitution v2.4.0
- Host tests: `test_sm_luminaria`, `test_politica_botao`, `test_codec_telemetria` **PASS**
- Device build: **PASS** (23692 bytes text)
- **QS-03–06, QS-18, QS-19 bench**: pending re-flash validation

## Phase 11 — Supervisory loop (2026-06-25)

- Removed pre-loop LoRa TX; first telemetry on first `while(1)` iteration only
- `servico_telemetria` skips when `radio_lora_ocupado()` — SM/GPIO/UART never blocked
- Tremo ADC mux: IO11→CHAN_1, IO8→CHAN_2 (`plataforma_init.c`)
- Device build: **PASS** (23640 bytes)
- Host tests: **PASS**
- **QS-19 bench**: pending re-flash validation

## Phase 10 — AC-only (2026-06-25)

- `MODO_OPERACAO_REDE_ATIVA` / `MODO_OPERACAO_AC_IDLE` (histórico — revertido na Phase 12)
- Grid loss → `modo=ocioso`, `led=000`, load OFF
- UART `modo=rede` / `modo=ocioso`
- Constitution v2.3.0
- Device build: **PASS** (23640 bytes text)
- Host tests: **PASS**

## Phase 9 — Remove deep sleep (2026-06-25)

- `OPERATING_MODE_DEEP_SLEEP` and `platform_sleep` removed
- Critical band with AC on: load OFF except momentary test; idle when AC lost
- Constitution v2.2.0 amended
- Device build: `make` in `sdk/ra08h-dp-lumen` **PASS** (23704 bytes text)
- Host tests: `test_sm_luminaria`, `test_politica_botao` **PASS**

## Remaining risks (T038)

1. **ADC calibration**: divider 10k/1k assumed; bench `adc_offset`/scale may be needed in `plataforma_adc_ler()`. Use QS-16 (`rede_mv`/`bateria_mv` vs multimeter).
2. **Absent threshold with charger coupling**: Phase 16 coupled absent (6000–6699 mV + mains); J3 open reading ≥6,7 V may need bench QS-13 refine.
3. **QS-19 supervisory loop**: after re-flash, confirm UART heartbeat ~1 s for 30 s; AC off → `modo=bateria` + lamps ON ≤2 s; `btn.test` responds with AC on.
4. **Hardware flash/QS-13–17**: requires explicit user authorization; re-flash after pull to verify UART format and GPIO on real board.
5. **GPIO polarity**: HIGH = LED ON per research §5; confirm on QS-15.
6. **Rail +12V below 10 V in production**: would fail mains enter — document measured rail per batch.
7. **GPIO iomux (fixed 2026-06-25)**: Tremo SDK requires `gpio_set_iomux(GPIOA, pin, 0)` before
   `gpio_init` on IO4/5/7/9/14/15; missing iomux caused UART OK but LEDs/buttons dead on bench.
8. **FR-036 mains poll 1 s**: IO11 `trilho_mv` every 1 s for `rede_presente`; IO8 `bateria_j3_mv`
   every 50 ms; UART labels independent of mode logic.

## Phase 14 — Reliability & doc sync (2026-06-25)

### Code changes (T106–T112)

| Task | Change | Build |
|---|---|---|
| T106 | Non-blocking UART (`platform_uart.c`) — FIFO wait cap, drop on full | PASS |
| T107 | `uart_diag.c` — emit on band/mode/LED/load/btn only | PASS |
| T110 | `diag_trace.c` — stubs unless `-DDP_LUMEN_TRACE` | PASS |
| T111 | Removed unused `BOARD_ADC_BATTERY_WAKE_MV` | PASS |
| T112 | `platform_tick.c` — `_POSIX_C_SOURCE` for host `usleep` | PASS |

LoRa TX budget uses **filtered** `adc.battery_mv` (not raw `vbat_j3_mv`).

### Hardware validation matrix (T108, T105, T114)

Fill `Result` and `Date` after each bench run. Domain/stub column from host tests.

| QS | Scenario | Stub/Domain | Hardware | Result | Date |
|---|---|---|---|---|---|
| QS-01 | Mains idle, lamps off, status LED on | `test_luminaire_sm` | Flash + UART | pending | |
| QS-02 | `btn.test` momentary lamp test | `test_luminaire_sm` | Hold test btn | pending | |
| QS-03 | Grid loss → auto-on ≤1 s | `test_luminaire_sm` | Remove AC | pending | |
| QS-04 | `btn.power` toggle battery / ignored mains | `test_button_policy` | Battery mode | pending | |
| QS-05 | Low battery LED both modes | `test_luminaire_sm` | VBAT ≤5.8 V | pending | |
| QS-06 | Green LED AC charging / battery charged | `test_luminaire_sm` | VBAT steps | pending | |
| QS-07 | Critical band forces load OFF | `test_luminaire_sm` | VBAT ≤5.4 V | pending | |
| QS-08 | UART format per contract | `uart_diag.c` | Serial capture | pending | |
| QS-09 | LoRa gateway v1.1 (LEDs + mains_rail) | `test_telemetry_codec` | Gateway + RF | pending | See gateway-decode-v11.md | |
| QS-15 | GPIO polarity LEDs/lamp | — | Visual | pending | |
| QS-16 | ADC vs multimeter | — | Compare mV | pending | |
| QS-19 | 30 s no UART freeze | `loop_diag` stall | Monitor 70 s+ | pending | |
| QS-20 | Mains loss → `mode=battery`, status LED off | `test_board_adc_mains_filter` | Remove AC | pending | |

**QS-19 pass criteria**: `DP-LUMEN DBG reason=heartbeat` every ~1 s for ≥60 s; no silent
gap >2 s; optional `reason=stall` must not appear.

**QS-20 pass criteria**: within 2 s of AC removal: `mode=battery`, `mains=0`, `led` digit 0 = 0,
lamps ON (unless test held at transition).

### QS-09 bench procedure (payload v1.1)

**Prerequisites**: dp-lumen flashed with Phase 15 firmware; gateway updated per
[`gateway-decode-v11.md`](./contracts/gateway-decode-v11.md) (`PAYLOAD_LEN=4`, 5-byte frames).

| Step | Setup | Expected gateway decode | Host golden (`test_telemetry_codec`) |
|---|---|---|---|
| 1 | Mains on, VBAT ~6.7 V, charged on AC | `id=4`, `mains=1`, `pct≈100`, `led_status=1`, `led_load=0`, `mode_battery=0` | `flags=0x09`, `rail=187` @ 11.0 V mains_mv |
| 2 | Remove mains (QS-03) | `mains=0`, `mode_battery=1`, `load_on=1`, `rail=0` | `flags=0x50` (battery + mode), `pct≈26` @ 5.75 V |
| 3 | Critical VBAT (QS-07) | `pct=0`, `load_on=0` | `flags=0x09`, `rail=149` @ 10.384 V mains |

Compare gateway `mains_mv` decode with UART `mains_mv=` within ±10 %. On-air frame
length **5 bytes** after gateway `crypt` inverse (checksum + 4 payload bytes).

**Stub pre-check** (no RF): `bash scripts/run-host-tests.sh` — `test_telemetry_codec: OK`.

### Bench capture 2026-06-25 (monitor terminal, pre–Phase-14 re-flash)

| QS | Evidence | Result | Notes |
|---|---|---|---|
| QS-19 | ticks 25415–26055 (~32 s window), heartbeat every 20 ticks, `stage=end`, no `reason=stall` | **pass** (partial) | Total runtime tick>26k (~22 min); re-flash without `-DDP_LUMEN_TRACE` recommended |
| QS-08 | `mode=mains mains=1 batt=normal load=off led=100 btn=none mains_mv=… vbat_mv=…` | **pass** | Matches `contracts/uart-diagnostics.md` EN format |
| QS-15 | `led=100` stable in mains/normal | pending visual | Log coherent; GPIO not visually confirmed |
| QS-16 | `mains_mv≈11143`, `vbat_mv≈5870` | pending meter | Multimeter compare not recorded |
| QS-09 | `lora_busy=0`, `telem_sup` counting down | pending gateway | No gateway capture in session |
| QS-20 | — | pending | AC removal not exercised in this capture |

**Watchdog (T121):** after re-flash expect `DP-LUMEN BOOT reset_reason=power_on` (or `iwdg` after WDT test).

## Phase 16 — Phantom VBAT / coupled absent (2026-06-25)

### Firmware

- `battery_band_classify(mv, mains_present, …)` — coupled absent when `mains=1` and
  `6000 ≤ vbat_mv ≤ 7200 mV` (provisional; research §19).
- `luminaire_sm` and `telemetry` pass `mains_present` into classifier / `battery_pct`.
- Host tests: `test_battery_band`, `test_luminaire_sm` (`teste_fantasma_vbat_acoplado_rede`).

### Phantom bench matrix (QS-13 / QS-16 — fill after multimeter session)

| Scenario | UART `vbat_mv` | Multimeter J3 | UART `batt` (expected) | Measured `batt` | Date |
|---|---|---|---|---|---|
| J3 open, AC on | | | `absent` | pending | |
| J3 open, AC off | | | `absent` if `< 4.5 V` or per §19 | pending | |
| Pack UP645 ~6.0 V, AC on | | | `normal`/`low` or `absent` if ≥ 6000 mV | pending | |
| Pack ~6.7 V charged, AC on | | | `charged` if `vbat_mv` > 7200 mV | pending | |
| Pack defective ~6 V, AC off | | | `normal`/`low` | pending | |

**Provisional notes** (pre-matrix): open J3 + AC reported ~6.0 V phantom (`normal` before
fix); charger coupling §9 cites 6.5–7.5 V. Firmware window 6000–7200 mV with `mains=1`
targets false `normal`/`charged` on empty holder.

### Revalidation after flash

| QS | Expect after Phase 16 | Hardware |
|---|---|---|
| QS-13 | `batt=absent`, `led=100`, `battery_pct=0` | pending |
| QS-06 | Green ON on AC when `normal`/`low` and `vbat_mv` < 6000 mV or no coupled rule | pending |
| QS-09 | Gateway `pct=0` with J3 open + AC | pending |

### QS-21 — sag / current (hardware-battery-presence.md)

| Step | Open J3 + AC | Pack + AC | Pass? |
|---|---|---|---|
| `vbat_mv` / V J3 | | | pending |
| Charge I (mA) | | | pending |
| ΔV on 200 ms lamp pulse | | | pending |

Device build: run `bash scripts/ra08h-action.sh build` after pull.

## Boot mains warm-up (2026-06-25)

**Problem**: After reset (incl. IWDG), `board_adc_init()` cleared `mains_present` but boot
only polled mains once in 5×50 ms → `luminaire_sm_init(false)` with `mains_mv≈11 V` → false
battery emergency and lamp load while AC stayed on J1.

**Fix**: `board_adc_boot_warmup()` — force `REDE_POLLS_ESTAVEIS` (3) mains polls before
`luminaire_sm_init` (~250 ms total). Host: `test_board_adc_mains_filter` boot cases.

## Phase 17 — Post-power stability / IWDG + boot grace (2026-06-25)

### Firmware

- `platform_watchdog_init()` moved to immediately before main `while(1)`; feed after
  `lora_radio_init`, `board_adc_boot_warmup`, first `luminaire_sm_apply_outputs`.
- `LUMINAIRE_BOOT_GRACE_TICKS` (100) — `SPOTLIGHT` forced OFF 5 s post-reset (FR-012c).
- `platform_adc_read()` feeds WDT during EOC busy-wait (every 16K iterations).
- `luminaire_sm_boot_grace_active()` for diagnostics.

### Reset bench matrix (QS-22 — fill after 5 min capture)

| Power-on time | Last line before BOOT | `reset_reason` | `load` | `stage` | `vbat_mv` | Notes |
|---|---|---|---|---|---|---|
| | | | | | | pending |

### QS-22 pass criteria

| Check | Expect | Hardware |
|---|---|---|
| 5 min AC on J1 | No repeating `iwdg`/`bor` | pending |
| First 5 s | `load=off`, no lamp flash | pending |
| Steady state | `mode=mains`, heartbeat continuous | pending |

### Deferred (hardware)

- QS-21 sag validation — no near-term PCB revision
- I-19 charge shunt, I-20 sag firmware path

## Phase 18 — Battery health via discharge (2026-06-25)

### Firmware

- `battery_discharge_health.c` — passive sessions when `battery`+`load`; `t_to_low`, slope, SOH.
- `battery_health_store.c` + `platform_flash_store.c` — flash page `0x0801F000`, schema `BHS1`.
- LoRa v1.2: byte 3 = `soh_pct` in battery mode; flag bit 7 session-end uplink.
- UART: `health=`, `soh=`, `t_low=`, `slope=`.

### Discharge bench matrix (QS-24 — fill after session)

| Scenario | `t_low` (UART) | `soh` | `health` | Flash baseline kept | Hardware |
|---|---|---|---|---|---|
| Pack charged, AC removed | pending | pending | pending | pending | pending |
| Second session same pack | pending | pending | ±10% vs first | pending | pending |
| J3 open | pending | 255/unknown | unknown | pending | pending |
| Weak pack (~5.5 V) | pending | pending | replace/degraded | pending | pending |

### Build

Host: `bash scripts/run-host-tests.sh` — includes `test_battery_discharge_health` and `test_lora_radio_busy`.
Device: `bash scripts/ra08h-action.sh build` — release profile ~28.7 KB text.

Device build: `DP_LUMEN_BUILD_PROFILE=release bash scripts/ra08h-action.sh build`

## Phase 19 — Operational reliability / memory / zero reset (2026-06-25)

### Root cause (bench)

First LoRa TX after boot suppress (~60 s): missing `LORA_IRQHandler`/`RTC_IRQHandler`
in `tremo_it.c` + infinite `SX126xWaitOnBusy` in SDK → main loop blocked → `iwdg`.

### Firmware fixes

| Area | Change |
|---|---|
| `tremo_it.c` | `LORA_IRQHandler`, `RTC_IRQHandler` (FR-050); `HardFault` → `system_reset()` |
| `sx1262-board.c` | Fork with bounded BUSY/SPI + WDT feed |
| `platform_watchdog.c` | reload `0xFFF` (~32 s); bounded `IWDG->SR` wait before feed |
| `main.c` / `lora_radio.c` | WDT feeds on telemetry TX; `uart_diag_set_lora_tx_fail` |
| `diag_config.h` | `release` vs `bench` profiles (FR-053) |
| `check-firmware-size.sh` | CI gate text≤30KB bss≤5KB |

### IWDG feed matrix (FR-051)

| Location | When |
|---|---|
| `main.c` loop | Start + end of each 50 ms tick |
| `main.c` telemetry | Before `lora_radio_send` |
| `lora_radio.c` | Before/after `Radio.Send`; before/after `Radio.IrqProcess` |
| `platform_flash_store.c` | Before/after erase; after program |
| `platform_init.c` | ADC EOC spin every 16K iterations |
| `sx1262-board.c` | BUSY/SPI spin every 16K iterations |

### Memory audit (release profile)

| Metric | Limit (SC-015) | Release build |
|---|---|---|
| text | ≤ 30720 | 28748 |
| bss | ≤ 5120 | 4992 |

Top `.text`: `radio.o`, `sx126x.o`, `main.o`, `uart_diag.o`. No SDK driver trim (T160).

### QS-25 soak matrix (30 min × 3 — execute on hardware)

| Run | Unexpected BOOT | Gateway frame @ ~60 s | Notes |
|---|---|---|---|
| 1 | pending | pending | |
| 2 | pending | pending | |
| 3 | pending | pending | |

Procedure: `quickstart.md` QS-25. Flash **release** profile.

### Deferred

- T161 coupled-absent LED oscillation — hardware confirmation required
