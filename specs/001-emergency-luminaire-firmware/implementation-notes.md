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
DP-LUMEN modo=rede rede=1 bateria=carregada carga=desligada led=101 botao=nenhum rede_mv=~11200 bateria_mv=~6730
```

Physical: status + load indicator LEDs ON; lamps OFF. If `led=101` but LEDs off → QS-15
(GPIO). `SPOTLIGHT.EN` does not control indicator LEDs in firmware.

## Phase 13 — Mains-loss transition fix (2026-06-25)

- `atualizar_filtro_rede`: `trilho_mv < 500 mV` → rede **ausente** (was ignored — root cause §17)
- `main.c`: suppress LoRa telemetry 2 s after `rede_presente` 1→0 (FR-042)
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
2. **Absent threshold with charger coupling**: J3 open + AC on may read 6.5–8.5 V — refine after QS-13 bench if false charged/absent.
3. **QS-19 supervisory loop**: after re-flash, confirm UART heartbeat ~1 s for 30 s; AC off → `modo=bateria` + lamps ON ≤2 s; `btn.test` responds with AC on.
4. **Hardware flash/QS-13–17**: requires explicit user authorization; re-flash after pull to verify UART format and GPIO on real board.
5. **GPIO polarity**: HIGH = LED ON per research §5; confirm on QS-15.
6. **Rail +12V below 10 V in production**: would fail mains enter — document measured rail per batch.
7. **GPIO iomux (fixed 2026-06-25)**: Tremo SDK requires `gpio_set_iomux(GPIOA, pin, 0)` before
   `gpio_init` on IO4/5/7/9/14/15; missing iomux caused UART OK but LEDs/buttons dead on bench.
8. **FR-036 mains poll 1 s**: IO11 `trilho_mv` every 1 s for `rede_presente`; IO8 `bateria_j3_mv`
   every 50 ms; UART labels independent of mode logic.
