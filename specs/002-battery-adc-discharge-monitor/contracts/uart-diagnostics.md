# Contract: UART Diagnostics (discharge session fields, no health)

**Feature**: `002-battery-adc-discharge-monitor`  
**Status**: Draft — delta over [001 uart-diagnostics.md](../../001-emergency-luminaire-firmware/contracts/uart-diagnostics.md)  
**Interface**: J2 UART TX, 115200 8N1

## Purpose

Field and bench diagnostics expose stable voltage and **raw discharge session** observables. Battery health judgment is **not** on the device.

## Product line format

One line per state change, button event, or ~1 s heartbeat when state changes or heartbeat forces emit.

```text
DP-LUMEN mode=<mode> mains=<0|1> batt=<band> load=<on|off> led=<status,battery,load> btn=<...> mains_mv=<mV> vbat_mv=<mV> sess_dur=<s> t_low=<s> slope=<mV/min> vbat_start=<mV> vbat_end=<mV>
```

### Field values (unchanged from 001 unless noted)

| Field | Values |
|-------|--------|
| `mode` | `mains`, `battery` |
| `mains` | `0` absent, `1` present |
| `batt` | `charged`, `normal`, `low`, `critical`, `absent` |
| `load` | `on`, `off` |
| `led` | three chars `1`/`0` — status, battery-low, load/charged |
| `btn` | `none`, `power`, `test`, `ignored:power`, `ignored:test` |
| `mains_mv` | +12V sense rail (filtered/cached per 001) |
| `vbat_mv` | Filtered battery voltage at J3 (validated samples only) |

### Session fields (new; replace health/SOH)

| Field | Meaning |
|-------|---------|
| `sess_dur` | Last completed or active session duration (seconds); `0` when idle |
| `t_low` | Seconds under load until `batt=low` in last session; `0` if not reached |
| `slope` | Signed mV/min (5 min window under load); `0` when idle |
| `vbat_start` | Session start voltage (mV); `0` when idle |
| `vbat_end` | Session end voltage (mV); `0` when idle |

After a valid session completes, the next product line MUST populate session fields from that session until a new session starts.

### Retired fields

| Field | Action |
|-------|--------|
| `health` | **Removed** — backend judges health |
| `soh` | **Removed** — backend computes SOH |

## Coherence rules

All FR-031 rules from 001 remain. Additionally:

- `vbat_mv` MUST reflect filtered validated voltage, not raw glitch samples.
- Session fields MUST be internally consistent (e.g. `vbat_end` ≥ 0 and ≤ plausible max when `sess_dur` > 0).

## Debug lines

Unchanged from 001: `DP-LUMEN DBG` (bench profile) may still print raw `vbat_j3_mv` for ADC bring-up; product `mode=` lines use filtered `vbat_mv` only.
