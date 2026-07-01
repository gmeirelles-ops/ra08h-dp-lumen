# Quickstart: VBAT Stability and Discharge Monitoring Validation

**Feature**: `002-battery-adc-discharge-monitor`  
**Scope**: ADC stability soak, discharge session UART, LoRa v1.3 decode  
**Prerequisites**: 001 quickstart setup (board, supplies, UART, optional gateway)

## Prerequisites

- dp-lumen board with firmware built from branch implementing 002
- USB-UART on J2 (115200 8N1) — `bash scripts/ra08h-action.sh monitor`
- Multimeter on J3 (+VBAT)
- Optional: `ra08h-dp-comm` gateway + `python3 scripts/decode-gateway-line.py --serial /dev/ttyUSB1`
- Adjustable DC on J3; +12 V or AC on J1 for mains

Flash only when explicitly authorized.

## Build

```bash
# Device firmware
cd sdk/ra08h-dp-lumen && make

# Host unit tests
cmake -B build -S . && cmake --build build && ctest --test-dir build
```

## Bench scenarios

### QS-002-01 — Mains soak, stable batt/pct (SC-001, SC-002)

1. Mains on; battery ~5.9–6.0 V at J3 (normal band).
2. Load off; run **30 minutes**.
3. **Expect**:
   - UART `batt=normal` (or `charged` if ≥6.7 V) — no flip to `absent`/`charged` from spikes.
   - No `health=` or `soh=` in product lines.
   - Gateway `pct` stable within ±5 of local `battery_pct` if LoRa uplinks occur.
4. Compare multimeter vs UART `vbat_mv` on heartbeat — within ±10% (SC-005).

**Pass**: Zero spurious `batt=absent` or `pct=0` while meter stable in normal band.

### QS-002-02 — ADC glitch rejection (FR-001, FR-003)

1. With stable bench setup, capture serial log during normal operation.
2. **Expect**: DBG `vbat_mv` (raw) may differ slightly from product `vbat_mv` (filtered).
3. **Expect**: No product line shows impossible `vbat_mv` (>9000 or absurd millions).
4. If ESD/noise injected, band/pct may not change on a single bad sample.

**Pass**: Filtered path never logs out-of-range mV on product lines.

### QS-002-03 — UART session fields (SC-004, FR-011)

1. Remove mains; confirm auto-on (001 QS-03).
2. Keep load on in battery mode ≥15 s (prefer until `batt=low` if possible).
3. Toggle load off or restore mains to end session.
4. **Expect** on next product UART line:
   - `sess_dur≥10`, `vbat_start>0`, `vbat_end>0`
   - `t_low>0` if low band reached, else `0`
   - `slope` negative or zero while discharging
   - **No** `health=` or `soh=`

**Pass**: Session fields populated; health fields absent.

### QS-002-04 — LoRa v1.3 battery mode (SC-003, FR-015–016)

1. Run QS-002-03 with gateway decode running.
2. During battery mode uplinks, **expect** decode output includes decoded VBAT from byte 3 when `mode_bat=1` (after script update).
3. On session end, **expect** one uplink with `discharge_session_end` (or `flags` bit 7) set.
4. Decoded `vbat_mv` within ±8 mV of multimeter at uplink time.

**Pass**: At least one session-end uplink; encoded voltage plausible.

### QS-002-05 — Mains mode byte 3 unchanged (FR-014)

1. Mains on; stable +12 V rail.
2. Gateway decode **expect**: `mains_rail` / `mains_mv` as v1.1; byte 3 not interpreted as VBAT.

**Pass**: No regression in AC telemetry.

### QS-002-06 — No flash health write (FR-009)

1. Complete QS-002-03.
2. Power-cycle device; **expect**: no restored SOH/baseline from flash (session fields zero until new discharge).
3. Optional: verify boot does not stall on missing `BHS1` page.

**Pass**: No dependency on flash health store; boot normal.

## Host decode check

After firmware + script update:

```bash
python3 scripts/decode-gateway-line.py --serial /dev/ttyUSB1
```

Look for `vbat_mv=` (decoded) when `mode_bat=1` and stable `pct` during QS-002-01.

## Regression

Run 001 scenarios QS-01, QS-03, QS-06 briefly to confirm mode/button/LED behavior unchanged.

## References

- [spec.md](./spec.md) — FR/SC
- [contracts/telemetry-lora-v13.md](./contracts/telemetry-lora-v13.md)
- [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md)
- [001 quickstart](../001-emergency-luminaire-firmware/quickstart.md) — base bench setup
