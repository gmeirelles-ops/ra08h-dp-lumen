# Quickstart: Emergency Luminaire Firmware Validation

**Feature**: `001-emergency-luminaire-firmware`  
**Scope**: US1 + US2 + UART diagnostics + **P3 LoRa P2P uplink** — US4 panic **deferred**

> **UART (2026-06-25)**: linhas de diagnóstico em português — ver
> [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md) e
> [nomenclatura-codigo.md](./nomenclatura-codigo.md).

## Prerequisites

- dp-lumen board (KiCad v0.0.1) with RA-08H programmed with firmware under test
- Adjustable DC supply for +VBAT (4.5 V – 7.0 V) on J3
- +12 V source to simulate mains rail (or AC input J1 with grid power)
- USB-UART adapter on J2 (115200 8N1)
- Multimeter for VBAT verification
- For QS-09: a `ra08h-dp-comm` gateway powered and connected to its host UART
  (915 MHz P2P), to receive dp-lumen uplinks

## Build / Flash / Monitor (status-bar buttons)

The devcontainer (`ra08h-env`, SDK at `/sdk`) provides `julynx.project-actions`
status-bar buttons that run in `sdk/ra08h-dp-lumen`:

- **🔨 Build** → `make`
- **🧹 Clean** → `make clean`
- **🚀 Flash** → `make flash` (board in BOOT/download mode; `SERIAL_PORT`/`SERIAL_BAUDRATE`)
- **📺 Monitor** → `python3 -m serial.tools.miniterm /dev/ttyUSB0 115200`

The same actions exist in `.vscode/tasks.json`. Host logic/unit-test build stays
separate (`cmake -B build -S .` / `ctest`).

Flash only when explicitly authorized (requires user approval per AGENTS.md).

## Bench scenarios

### QS-01 — Mains present, idle (SC-001)

1. Apply +12 V mains sense (or AC on J1).
2. Set VBAT to 6.8 V.
3. **Expect**: `led.status` ON; lamps OFF; `led.load` OFF (bateria já carregada); `led.battery` OFF.
4. UART: `mode=mains mains=1 batt=charged load=off led=100`

### QS-02 — Test button momentary (SC-003, mains)

1. With mains present, press and **hold** `btn.test`.
2. **Expect**: lamps ON only while held.
3. Release `btn.test` → lamps OFF immediately (no latch/toggle).
4. Press `btn.power` → no effect; UART `btn=ignored:power`.

### QS-03 — Grid loss, auto-on (SC-002)

1. Start with mains on, lamps off.
2. Remove mains within 2 s measurement window.
3. **Expect**: lamps ON automatically; `led_rede` OFF; `modo=bateria rede=0 carga=ligada`.
4. Press `btn.test` → no effect (`btn=ignored:test`).

### QS-04 — Power button toggle in battery mode

1. Start QS-03 (battery mode, lamps on).
2. Press `btn.power` → lamps toggle OFF; UART `btn=power`.
3. Press again → lamps ON.
4. With mains on, press `btn.power` → no effect; UART `btn=ignored:power`.

### QS-05 — Low battery indicator (both modes)

1. Mains **on**.
2. Lower VBAT to 5.7 V.
3. **Expect**: `led.battery` ON.
4. Remove mains → `led.battery` remains ON in battery mode (`mode=battery`).

### QS-06 — Green LED: charging (AC) vs charged (battery)

1. Mains on, VBAT **6.0 V** (normal, ainda carregando).
2. **Expect**: `led.status` ON; `led.load` ON (`led=110`).
3. Raise VBAT to **6.8 V** (charged).
4. **Expect**: `led.load` OFF — só azul (`led=100`).
5. Remove mains → `led.load` ON again (`mode=battery`, `led=001`).
6. Lower VBAT below charged threshold with mains on.
7. **Expect**: `led.load` ON (proxy de carregamento).

### QS-07 — Critical band (AC and battery)

1. Mains **on**, lower VBAT to 5.3 V.
2. **Expect**: `mode=ac batt=critical load=off led=010` (`led.battery` ON).
3. Hold `btn.test` → lamps ON while held; release → OFF.
4. Remove mains → `mode=battery batt=critical load=off`; `led.battery` ON; `btn.power` ignored.

### QS-08 — UART diagnostics (FR-021)

1. Run QS-03 while capturing serial.
2. **Expect**: line with `mode=battery mains=0` on transition.

### QS-09 — LoRa P2P uplink reception (FR-017, FR-018, SC-005) — payload v1.1

1. Gateway `ra08h-dp-comm` powered; stock `app.c` relay is sufficient (no flash required
   for v1.1). See [gateway-decode-v11.md](./contracts/gateway-decode-v11.md).
2. Capture gateway UART; decode with `python3 scripts/decode-gateway-line.py --serial PORT`
   or paste lines into `decode-gateway-line.py '…'`.
3. Boot dp-lumen with mains present, VBAT ~6.8 V, status + charged LEDs on.
4. **Expect** decoded payload: `product_id=4`, `mains_present=1`, `battery_pct≈100`,
   `led_status=1`, `led_load=0` (AC charged), `mains_rail` decodes to `mains_mv` within ±10 % of
   UART `mains_mv` (compare multimeter on +12V rail).
5. Remove mains → lamps auto-on (QS-03).
6. **Expect** within ≤ 60 s: `mains_present=0`, `mode_battery=1`, `load_on=1`,
   `mains_rail=0`, LEDs per state machine.
7. Heartbeat ≥ 15 min unchanged (FR-019).
8. Critical VBAT (QS-07): `battery_pct=0`, `load_on=0`, `led_battery` per band.

**Host pre-check**:

```bash
bash scripts/run-host-tests.sh
python3 scripts/decode-gateway-line.py --self-test
```

### QS-10 — Panic long-press (FR-022, SC-007, SC-008)

1. Mains off, VBAT 6.5 V, panic idle.
2. Short-press `btn.power` → lamps toggle (US1); UART `panic=idle`.
3. Hold `btn.power` ≥ 3 s.
4. **Expect**: UART `panic=active`; gateway frame with `status_flags` bit2 = 1 within ≤ 60 s.
5. Wait 30 s.
6. **Expect**: repeat frame with bit2 = 1 (FR-024).
7. Long-press ≥ 3 s again.
8. **Expect**: `panic=idle`; next uplink bit2 = 0.

### QS-11 — Panic inhibited on mains (FR-026)

1. Mains on, hold `btn.power` ≥ 3 s.
2. **Expect**: no panic; UART `btn=ignored:power` for short press; `panic=idle`.

### QS-12 — Panic vs emergency regression (US1)

1. During `panic=active`, remove mains.
2. **Expect**: lamps auto-on within 1 s (SC-002 unchanged).

### QS-13 — AC on, battery absent (US6, SC-010)

1. Connect AC on J1; leave J3 open (no battery pack).
2. Reset module; capture serial for ≥ 2 s.
3. **Expect UART**: `mode=mains mains=1 batt=absent load=off led=100` (status ON only).
   `vbat_mv` may read ~6000–7200 mV (phantom/coupled) — still `batt=absent` (research §19).
4. **Expect physical**: `led.status` ON; `led.load` OFF; lamps OFF.
5. **Expect**: `batt` never `charged` after stabilization; LoRa `battery_pct=0`.

### QS-14 — AC off, battery charged (US6)

1. Remove mains; set VBAT to 6.8 V on J3.
2. Reset; capture serial.
3. **Expect UART**: `mode=battery mains=0 batt=charged load=on led=001`.
4. **Expect physical**: `led.load` ON; lamps ON; `led.status` OFF.

### QS-15 — LED triplet vs physical LEDs (SC-011)

1. Run QS-01, QS-13, QS-14 while observing all three indicator LEDs.
2. For each UART line, map `led=XYZ` digits to status / battery / load LEDs.
3. **Expect**: 100% match between UART triplet and visible LED states.

### QS-21 — Battery presence / sag validation (hardware, **deferred**)

> **Status**: Deferred — no near-term PCB revision. See
> [`hardware-battery-presence.md`](./hardware-battery-presence.md). Phase 17 uses
> firmware-only boot grace + IWDG fixes instead.

Prerequisites: multimeter; see [`hardware-battery-presence.md`](./hardware-battery-presence.md).

1. J3 open + AC on: record `vbat_mv`, multimeter V at J3, charge current (mA).
2. Pack ~6.5 V + AC on: same.
3. Hold `btn.test` ~200 ms (lamps ON) for open J3 vs pack: record **ΔV** at J3 and in UART.
4. Confirm in KiCad: lamp load (Q5) shares **+VBAT** net with IO8 divider.
5. **Pass for sag firmware**: clear ΔV gap between open J3 and pack; charger current during pulse < 450 mA.

### QS-22 — Post-power stability (5 min, Phase 17)

1. AC on J1; open serial monitor 115200; power-cycle module.
2. Capture UART for **≥ 5 min** without touching buttons.
3. **Expect boot line**: `reset_reason=power_on` (first boot) or documented cause — **not** repeating `iwdg`/`bor`.
4. **Expect first 5 s**: `load=off` even if `mode=battery` (boot grace FR-012c); no visible lamp flash with stable AC.
5. **Expect steady state**: `mode=mains mains=1` with AC on J1; heartbeat ~1 s; `stage=end` without `stall`.
6. **On each unexpected `DP-LUMEN BOOT`**: note UART line **immediately before** reset — tabulate:

   | Field | Value |
   |---|---|
   | `reset_reason` | |
   | `load` | |
   | `stage` | |
   | `vbat_mv` | |
   | Elapsed since power-on | |

7. **Pass**: zero or rare unexpected resets; no lamp flash in first 5 s with AC stable.

### QS-25 — 30 min soak / zero reset (Phase 19, SC-014, SC-016)

1. Build **release** profile: `DP_LUMEN_BUILD_PROFILE=release bash scripts/ra08h-action.sh build`
2. Flash; AC on J1; `load=off`; monitor 115200; gateway decode on `/dev/ttyUSB1` @ 9600.
3. Run **30 min** without button presses; log every `DP-LUMEN BOOT`.
4. **Expect**: zero `reset_reason=iwdg`/`bor`/`wdg`; heartbeat UART ≤ 2 s throughout.
5. **Expect**: ≥ 1 valid gateway frame after ~60 s (first TX after boot suppress).
6. **Pass**: repeat **3×** with power-cycle between runs.
7. Tabulate per run:

   | Run | Unexpected BOOT count | First gateway frame (s) | Notes |
   |---|---|---|---|
   | 1 | | | |
   | 2 | | | |
   | 3 | | | |

### QS-26 — Firmware size gate (Phase 19, SC-015)

```bash
DP_LUMEN_BUILD_PROFILE=release bash scripts/ra08h-action.sh build
bash scripts/check-firmware-size.sh
```

**Expect**: exit 0; `text ≤ 30720` bytes, `bss ≤ 5120` bytes.

### QS-24 — Discharge health / SOH (Phase 18)

1. Install charged UP645 on J3; note multimeter voltage.
2. Remove AC from J1; wait for `mode=battery`, `load=on` (auto-on after boot grace).
3. Monitor UART until `batt=low` or user toggles load off.
4. **Expect**: `health=` transitions from `unknown` to `good`/`degraded` after first valid session; `soh` 0–100; `t_low` > 0.
5. On session end (load off or mains return): LoRa uplink with `health_session` bit (gateway decode v1.2).
6. Power-cycle; **expect** `soh`/`health` restored from flash baseline.
7. Repeat with weak/defective pack or J3 open — open J3 MUST yield `health=unknown` or invalid session.

### QS-16 — ADC mV vs multimeter (SC-012)

1. With AC on J1, measure **+12V rail** at test point (not AC voltage at J1).
2. Measure J3 battery voltage with multimeter.
3. Compare to `mains_mv` and `vbat_mv` in UART.
4. **Expect**: `vbat_mv` within ±10% of J3 (e.g. ~6935 mV for 6.935 V pack);
   `mains_mv` within ±10% of +12V rail (~10600–11300 mV typical with AC on J1).
   J1 AC (127–130 V) does **not** appear in UART.

### QS-17 — ADC channel assignment and mains detection (FR-034, FR-035)

1. AC on J1, battery ~6.9 V on J3.
2. **Expect UART** (within ~1 s of reset):

   ```text
   DP-LUMEN mode=mains mains=1 batt=charged load=off led=100 mains_mv=~11200 vbat_mv=~6730
   ```

3. **Expect physical**: status (blue) + load (green) indicator LEDs ON; lamps OFF.
4. If `mains_mv` tracks battery and `vbat_mv` tracks rail, ADC pins are still swapped
   — fail and check `board_pins.h` (IO8=VBAT, IO11=+12V).
5. If UART shows `led=100` but status LED is off, run QS-15 (GPIO polarity);
   `SPOTLIGHT.EN` does not drive indicator LEDs in firmware.

### QS-18 — AC ↔ battery transition (FR-036)

1. AC on J1, reset; wait for `mode=ac mains=1`.
2. Disconnect J1; within **≤2 s** expect `mode=battery mains=0`, lamps ON, `led.status` OFF.
3. `btn.power` toggles load; `btn.test` → ignored.
4. Reconnect J1; within **≤2 s** expect `mode=ac mains=1`, lamps OFF, `led.status` ON.
5. Hold `btn.test` → lamps ON while held; release → OFF.

### QS-19 — Supervisory loop liveness (FR-037, FR-038, SC-013)

1. AC on J1, open serial monitor 115200, reset.
2. **Expect**: first line ≤ 2 s; then **heartbeat ~1 s** even if state unchanged (watch ≥ 30 s).
3. Hold `btn.test` → lamps ON while held; UART `btn=test` on transition.
4. Remove J1 → within **≤2 s** `mode=battery`, lamps ON, `led.status` OFF (not stuck on first state).
5. Reconnect J1 → `mode=ac` within **≤2 s**.
6. **Fail symptom**: UART silent after first line, buttons dead, LEDs frozen — loop blocked
   (see research.md §15); re-flash after Phase 13 implement.

### QS-20 — Grid loss with buttons, status LED off (FR-040/041)

1. AC on J1; optionally hold `btn.test` then release (lamps OFF).
2. Remove J1; within **≤2 s** expect `mode=battery mains=0`, `led` first digit `0`
   (`led.status` OFF), lamps ON (auto-on).
3. UART heartbeat continues ≥ 30 s; `btn.power` toggles load.
4. **Fail**: `led.status` stays ON with `mains=0` or UART stops — mains filter bug (§17).

## Pass criteria

All scenarios QS-01 through QS-19 pass on hardware. QS-25 (30 min soak × 3) and QS-26
(size gate) required for Phase 19 sign-off. Unit tests for domain,
`codec_telemetria`, and **`panic_sm`** pass on host:

```bash
cmake -B build -S .
cmake --build build
ctest --test-dir build --output-on-failure
```

## Out of scope for this quickstart

- Remote command downlink tests (SC-006 — radio is TX-only; downlink excluded, FR-020)
- LoRaWAN join / network-server validation (not used; P2P only)

## References

- [data-model.md](./data-model.md) — states and transitions
- [nomenclatura-codigo.md](./nomenclatura-codigo.md) — mapeamento inglês → português
- [contracts/uart-diagnostics.md](./contracts/uart-diagnostics.md) — log format
- [contracts/telemetry-lora.md](./contracts/telemetry-lora.md) — LoRa payload incl. panic bit2
- [vendor/ra08h-panic/PORT_MAP.md](../../vendor/ra08h-panic/PORT_MAP.md) — panic port map
