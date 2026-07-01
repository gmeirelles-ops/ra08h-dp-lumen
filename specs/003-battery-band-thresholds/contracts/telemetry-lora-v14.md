# Contract: LoRa Telemetry v1.4 (VBAT encoded base 3800 mV)

**Feature**: `003-battery-band-thresholds`  
**Status**: Active — supersedes v1.3 `vbat_encoded` base from `002`  
**Gateway**: `scripts/decode-gateway-line.py`

## Change from v1.3

| Item | v1.3 | v1.4 |
|------|------|------|
| `vbat_encoded` base | 5400 mV | **3800 mV** |
| Aligns with | old critical | new **critical** band |

Payload size, flags, byte 2 `battery_pct` formula unchanged except pct uses 3800–6700 mV span.

## `vbat_encoded` (battery-emergency mode, byte 3)

```text
vbat_encoded = clamp((vbat_mv - 3800) / 8, 0, 255)
decode: vbat_mv ≈ 3800 + vbat_encoded * 8  (±8 mV)
```

Range ~3800–5840 mV in 8 mV steps (byte 255 → 5840 mV).

## Detection

Host decoder sets `ver=v1.4` when firmware reports 003+ or when product policy selects base 3800 for `mode_bat=1` frames from dp-lumen builds after this feature.

## Migration

Backend MUST NOT assume base 5400 for new firmware. Use firmware version or dual-decode during rollout.
