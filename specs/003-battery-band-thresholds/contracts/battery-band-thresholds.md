# Contract: Battery Band Thresholds (canonical)

**Feature**: `003-battery-band-thresholds`  
**Status**: Active — supersedes VBAT band table in `001` spec/research §2

## UP645 6V at J3 (filtered mV)

| Band | Enter (mV) | Exit hysteresis (mV) |
|------|------------|----------------------|
| `charged` | ≥ 6700 | stay until < 6600 |
| `normal` | between charged exit and low entry | — |
| `low` | ≤ 4000 | leave when > 4300 |
| `critical` | ≤ 3800 | leave when > 4100 |
| `absent` | < 3500 or > 8500 | — |

## Coupled absent (mains present)

VBAT 6000–6699 mV → `absent` (J3 open ghost). Unchanged.

## LED rules (unchanged logic, new thresholds)

- `led.battery` ON iff `batt` is `low` or `critical`.
- `led.load` AC: ON while not `charged` (and not absent/critical per 001).
- `SPOTLIGHT`: OFF in `critical`/`absent`; `btn.power` ignored in `critical`.

## Percentage (telemetry byte 2)

```text
battery_pct = clamp((vbat_mv - 3800) * 100 / (6700 - 3800), 0, 100)
```

## ADC validation

Samples below **3500 mV** or above **9000 mV** rejected before EWMA (002).
