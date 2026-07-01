# Contract: UART Diagnostics

**Feature**: `001-emergency-luminaire-firmware`  
**Status**: Active (P1+P2+US6)  
**Interface**: J2 programming header — UART TX from module  
**Baud**: 115200 8N1 (default; configurable in platform layer)

## Purpose

Field support reads structured single-line logs without exposing LoRa keys or RF
parameters (constitution IV). Extended fields (`mains_mv`, `vbat_mv`) support bench
calibration (FR-032).

**Language (2026-06-25)**: product UART uses **English** field names and values.
Portuguese names in older specs are deprecated; see [nomenclatura-codigo.md](../nomenclatura-codigo.md).

## Log format

One line per state change, debounced button event, or periodic heartbeat (~1 s).
Voltage fields appear on heartbeat and when emitted; product lines do **not** emit
on every mV twitch (band/mode/LED/load/button changes only).

```text
DP-LUMEN mode=<mode> mains=<0|1> batt=<band> load=<on|off> led=<status,battery,load> btn=<...> mains_mv=<mV> vbat_mv=<mV> health=<unknown|good|degraded|replace> soh=<0-255> t_low=<s> slope=<mV/min>
```

### Field values

| Field | Values |
|---|---|
| `mode` | `mains`, `battery` |
| `mains` | `0` absent, `1` present (IO11 rail filter, FR-036) |
| `batt` | `charged`, `normal`, `low`, `critical`, `absent` |
| `load` | `on`, `off` |
| `led` | three chars — `1`/`0` for status, battery-low, charged LEDs |
| `btn` | see table below |
| `mains_mv` | unsigned mV on +12V sense rail (post-divider) |
| `vbat_mv` | unsigned mV on battery sense (filtered EMA for display) |
| `health` | `unknown`, `good`, `degraded`, `replace` (Phase 18 discharge SOH) |
| `soh` | 0–100 % vs baseline; `255` = unknown |
| `t_low` | Seconds under load until `batt=low` in last completed session |
| `slope` | Signed mV/min (rolling 5 min under load) |

**Coupled absent (research §19)**: `vbat_mv` alone does not prove a pack is installed.
With `mains=1`, readings in ~6000–7200 mV on open J3 may still yield `batt=absent`.
Compare UART `batt` with physical J3 when calibrating.

### Coherence rules (FR-031)

- `led` digit 0 (status) MUST match `mains` (1 → ON, 0 → OFF).
- `led` digit 1 (battery) MUST be 1 iff `batt` is `low` or `critical`.
- `led` digit 2 (load/charged): ON when AC charging (`normal`/`low`) or battery `charged`; OFF when `absent` or AC `charged`.
- `load=on` MUST match lamp output; `led` triple MUST match GPIO.
- Contradictory combinations are contract violations.

### `btn` values

| Value | Meaning |
|---|---|
| `none` | Tick with no button activity |
| `power` | `btn.power` accepted (battery mode) |
| `test` | `btn.test` accepted (mains mode) |
| `ignored:power` | Press in mains mode or critical band |
| `ignored:test` | Press in battery mode |

## Debug lines (non-product)

Build profiles (FR-053) via `DP_LUMEN_BUILD_PROFILE=release|bench` in Makefile:

| Profile | Product `mode=` lines | `DP-LUMEN DBG` loop stage | `lora_tx=fail` suffix |
|---|---|---|---|
| `release` (default) | yes | no | no |
| `bench` | yes | yes | yes on failed `lora_radio_send` |

Controlled by `components/diag/diag_config.h` (rebuild after profile change).

- `DP-LUMEN DBG` — loop supervisor (`loop_diag.c`); **bench profile only**
- `DP-LUMEN mode=…` — product state lines (`uart_diag.c`)
- `DP-LUMEN TRACE` — verbose bench trace (`diag_trace.c`); enable **`DP_LUMEN_TRACE`**
  separately in `diag_config.h` (not included in `MONITOR_LOG` — too heavy for USB UART)

`DP-LUMEN BOOT reset_reason=…` always prints once at boot.

## Examples

```text
DP-LUMEN mode=mains mains=1 batt=charged load=off led=100 btn=none mains_mv=12100 vbat_mv=6850
DP-LUMEN mode=mains mains=1 batt=absent load=off led=100 btn=none mains_mv=11950 vbat_mv=6100
DP-LUMEN mode=mains mains=1 batt=absent load=off led=100 btn=none mains_mv=11950 vbat_mv=2100
DP-LUMEN mode=battery mains=0 batt=low load=on led=010 btn=none mains_mv=0 vbat_mv=5750 health=good soh=92 t_low=1650 slope=-45
DP-LUMEN mode=mains mains=1 batt=critical load=off led=010 btn=none mains_mv=11200 vbat_mv=5300
```

## Rules

- Emit on: mode change, battery band change, load change, button event, heartbeat.
- First line after boot/reset MUST appear within 2 s when conditions are stable (FR-033).
- MUST NOT log credentials, LoRa keys, DevEUI, or join payloads.
- Rate limit: max 10 lines/s (burst protection).
- UART TX MUST NOT block the 50 ms supervisory loop (drop bytes if FIFO full).

## Consumer

Human technician via USB-UART adapter on J2 during bench and field diagnosis.

## Implementation

- Product: `components/diag/uart_diag.c` (`uart_diag_poll`, `uart_diag_init`)
- Loop debug: `components/diag/loop_diag.c` — prefix `DP-LUMEN DBG`
- Optional trace: `components/diag/diag_trace.c` — `-DDP_LUMEN_TRACE`
