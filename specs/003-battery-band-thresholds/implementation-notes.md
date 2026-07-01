# Implementation Notes — 003 Battery Band Thresholds

**Date**: 2026-06-30

## Validation

| Check | Result |
|-------|--------|
| `bash scripts/run-host-tests.sh` | PASS (8 tests) |
| `python3 scripts/decode-gateway-line.py --self-test` | PASS (v1.4) |
| `cd sdk/ra08h-dp-lumen && make` | PASS |

## Hardware (pending)

QS-003-01 … QS-003-06 per [quickstart.md](./quickstart.md).

## Breaking change reminder

Flash new firmware before soak; `batt=low` only at ≤4000 mV; gateway must decode LoRa **v1.4** (`vbat_enc` base 3800).
