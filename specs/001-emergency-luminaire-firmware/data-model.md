# Data Model: Emergency Luminaire Firmware

**Feature**: `001-emergency-luminaire-firmware`  
**Date**: 2026-06-25  
**Variant**: Dual mode (AC-active + battery-emergency)

> **Nomenclatura**: identificadores C em português — ver [nomenclatura-codigo.md](./nomenclatura-codigo.md).

## Overview

The firmware maintains a small set of typed states derived from ADC readings and
button events. Domain logic is pure where possible (testable without hardware).

## Entities

### OperatingMode (`modo_operacao_t`)

| Value (C) | Description |
|---|---|
| `MODO_OPERACAO_REDE_ATIVA` | Grid present (`AC_DETECT` = 1) — AC rules (test, indicators) |
| `MODO_OPERACAO_EMERGENCIA_BATERIA` | Grid absent (`AC_DETECT` = 0) — auto-on, power toggle, indicators |

### BatteryBand (`faixa_bateria_t`)

Derived from battery millivolts (post-calibration).

| Value (C) | Condition (V_in) |
|---|---|
| `FAIXA_BATERIA_CARREGADA` | ≥ 6.7 V |
| `FAIXA_BATERIA_NORMAL` | > 5.8 V and < 6.7 V |
| `FAIXA_BATERIA_BAIXA` | ≤ 5.8 V and > 5.4 V |
| `FAIXA_BATERIA_CRITICA` | ≤ 5.4 V |
| `FAIXA_BATERIA_AUSENTE` | < 4.5 V **or** > 8.5 V **or** (mains present and 6.0–7.2 V coupled phantom — §19) |

Hysteresis: when leaving `BAIXA`, require > 5.9 V to avoid LED flicker.

`led_bateria` em ambos os modos; `led_carga` com semântica híbrida (carregando no AC,
carregada em bateria).

## State Transitions

```text
    RedeAtiva  <------------------------>  EmergenciaBateria
         AC lost (IO11 stable 1 s)          AC restored (IO11 stable 1 s)
              auto-on load (unless test)     load -> Off, AC rules
```

### Transition table

| From | Event | To | Side effects |
|---|---|---|---|
| `REDE_ATIVA` | Mains absent (stable) | `EMERGENCIA_BATERIA` | `carga` → On (auto-on) unless `botao_teste_mantido` or critical/absent |
| `EMERGENCIA_BATERIA` | Mains present (stable) | `REDE_ATIVA` | `carga` → Off; apply AC indicator rules |
| `REDE_ATIVA` | `botao_teste_mantido` = true | — | `carga` → On (momentary, while held) |
| `REDE_ATIVA` | `botao_teste_mantido` = false | — | `carga` → Off |
| `EMERGENCIA_BATERIA` | `botao_power_pressionado` (edge) | — | `carga` toggle On/Off |
| `REDE_ATIVA` | VBAT ≤ 5.4 V (`CRITICA`) | — | `carga` → Off unless test held |
| `EMERGENCIA_BATERIA` | VBAT ≤ 5.4 V (`CRITICA`) | — | `carga` → Off; `btn.power` ignored |

## Validation Rules

- `btn.test` MUST drive `carga` only while held and only in `REDE_ATIVA`.
- `btn.test` MUST be ignored in `EMERGENCIA_BATERIA`.
- `btn.power` MUST toggle `carga` in `EMERGENCIA_BATERIA` (except critical/absent).
- `btn.power` MUST be ignored in `REDE_ATIVA`.
- `led_rede` MUST equal (`modo` = `REDE_ATIVA`).
- `led_bateria` MUST follow band rules in both modes.
- `led_carga` on AC: ON until `CHARGED`/`CRITICAL`/`ABSENT`; on battery: ON when `CHARGED`.
- When `bateria` = `CRITICA`, `carga` MUST remain OFF except momentary test with AC.
- For `BOOT_GRACE_TICKS` (100) after reset, `carga` MUST remain OFF regardless of mode;
  `luminaire_sm_boot_grace_active()` returns true while counter > 0.

## Boot grace (`grace_boot`)

| Field | Type | Description |
|---|---|---|
| `s_ticks_grace_boot` | `uint16_t` (static) | Countdown from 100; decremented each `luminaire_sm_update` |
| `LUMINAIRE_BOOT_GRACE_TICKS` | `100` | 5 s at 50 ms loop |

While `s_ticks_grace_boot > 0`: force `load = OFF`; block lamp via `btn.test` / `btn.power`.
On transition `1 → 0` in battery emergency (non absent/critical): apply FR-012b auto-on.

## Discharge health (`battery_discharge_health`)

| Field | Type | Description |
|---|---|---|
| `battery_health_t` | enum | `UNKNOWN`, `GOOD`, `DEGRADED`, `REPLACE` |
| `t_to_low_sec` | `uint16_t` | Seconds under load until `LOW` band |
| `slope_mv_per_min` | `int16_t` | Rolling 5 min dV/dt |
| `soh_pct` | `uint8_t` | 0–100 vs baseline; 255 = unknown |
| `baseline_t_to_low_sec` | `uint16_t` | First valid session reference (flash) |

Session: `Idle` → `Discharging` (battery+load, not grace) → end on load off / critical / AC return.

## Domain API

```c
void sm_luminaria_iniciar(estado_luminaria_t *estado, bool rede_presente, uint32_t bateria_mv);
void sm_luminaria_atualizar(estado_luminaria_t *estado, const entradas_luminaria_t *entradas,
                            diag_botao_t *diag_botao);
void sm_luminaria_aplicar_saidas(const estado_luminaria_t *estado);
// entradas: rede_presente, bateria_mv, botao_power_pressionado (borda), botao_teste_mantido (nível)
```

`faixa_bateria_de_mv(uint32_t bateria_mv, …)` — pure function, unit-tested (`test_faixa_bateria.c`).

## TelemetrySnapshot (`telemetry_snapshot_t`)

Built by `telemetry_snapshot_build(state, battery_mv, mains_mv, soh_pct, session_end)` for LoRa uplink
(contract v1.1 — 4-byte payload, 5 bytes on-air).

| Field | Source | LoRa encoding |
|---|---|---|
| `product_id` | `TELEMETRY_PRODUCT_ID` (4) | byte 0 |
| `mains_present` | `state.mains` | `status_flags` bit 0 |
| `load_on` | `state.load` | bit 1 |
| `panic_active` | US4 (future) | bit 2 |
| `led_status` | `state.led_status` | bit 3 |
| `led_battery` | `state.led_battery` | bit 4 |
| `led_load` | `state.led_load` | bit 5 — AC: charging proxy; battery: charged |
| `mode_battery` | `mode == EMERGENCIA_BATERIA` | bit 6 |
| `battery_pct` | `battery_pct_from_mv(battery_mv)` | byte 2 |
| `mains_rail` | `clamp((mains_mv - 8000) / 16, 0, 255)` if mains present; else `0` | byte 3 |

### Telemetry triggers (`telemetry_trigger_t`)

TX on change of: mode, battery band, load, mains, any LED flag, or `mains_rail`
delta ≥ `TELEMETRY_MAINS_RAIL_TRIGGER_DELTA` (2 steps ≈ 32 mV). Heartbeat 15 min
unchanged (FR-019).

