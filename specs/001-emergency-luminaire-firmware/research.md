# Research: Emergency Luminaire Firmware

**Feature**: `001-emergency-luminaire-firmware`  
**Date**: 2026-06-24  
**Phase**: 0 — resolves Technical Context unknowns for P1+P2

> **Nomenclatura (2026-06-25)**: identificadores C em português — [nomenclatura-codigo.md](./nomenclatura-codigo.md).

## 1. SDK / Toolchain (RA-08H / ASR6601)

**Decision**: Use the **Ai-Thinker ASR6601 SDK** (RA-08H official toolchain), not a
generic STM32CubeWL port, as the primary build and HAL layer.

**Rationale**: RA-08H integrates ASR6601 with LoRa radio firmware; the Ai-Thinker SDK
provides board support, LoRa stack hooks (for future P3), and programming flow aligned
with J2 (UART/BOOT/RST). Constitution mandates RA-08H as platform.

**Alternatives considered**:
- *STM32CubeWL*: closer to STM32WL5x but lacks Ai-Thinker LoRa integration and
  RA-08H module pin mapping out of the box; higher bring-up cost.
- *Keep ESP-IDF scaffold*: incompatible with on-board MCU; rejected.

**Action for implement**: Install SDK per Ai-Thinker documentation; replace root
`CMakeLists.txt` with SDK project layout; verify `idf.py`-free build gate.

---

## 2. ADC (ASR6601 — IO8 / IO11)

**Decision**: 12-bit ADC, **Vref = 3.3 V** (module `VCC`), channels mapped per
constitution: `IO11` (`ADC_IN0`) for +12V mains sense, `IO8` (`ADC_IN1`) for +VBAT.

**Rationale**: Schematic uses identical dividers R_upper=10k, R_lower=1k (R12/R14
for VBAT, R13/R15 for +12V). `V_adc = V_in × R_lower / (R_upper + R_lower) = V_in / 11`.

**Nominal count thresholds** (`counts = V_adc × 4095 / 3.3`):

| Quantity | V_in | counts |
|---|---|---|
| VBAT charged (≥ 6.7 V) | 0.609 V | ≥ 756 |
| VBAT low (≤ 5.8 V) | 0.527 V | ≤ 654 |
| VBAT wake (> 5.6 V) | 0.509 V | > 632 |
| VBAT critical (≤ 5.4 V) | 0.491 V | ≤ 609 |
| Mains present (+12 V nom.) | 1.091 V | ≥ 1353 |
| Mains enter hysteresis (+11 V) | 1.000 V | ≥ 1241 |
| Mains exit hysteresis (+9.9 V) | 0.900 V | ≤ 1117 |

**Sampling**: Average **8 consecutive samples** every **50 ms** tick; band and mains
detection use averaged value to reduce noise.

**Alternatives considered**:
- *External comparator for AC_DETECT*: not on schematic; rejected.
- *Single threshold without averaging*: rejected — noisy near band edges.

**Calibration**: Store `adc_offset` / scale in platform config after first bench
measurement; domain uses millivolts via `placa_adc_ler_bateria_mv()` / `placa_adc_amostrar()`.

---

## 3. AC_DETECT Hysteresis (FR-002)

**Decision**: Mains **present** when +12V ADC ≥ 1241 counts (~11 V); mains **absent**
when ≤ 1117 counts (~9.9 V). Require **stable reading for 200 ms** before mode change.

**Rationale**: Prevents lamp/indicator flapping when +12V rail droops at threshold.
200 ms × 50 ms tick = 4 consistent samples in band.

**Alternatives considered**:
- *No time filter*: fails edge-case flapping in spec.
- *1 s debounce*: too slow for SC-002 (≤ 1 s lamp on after grid loss).

---

## 4. Deep Sleep (FR-014 / FR-015) — **SUPERSEDED**

> **Status (2026-06-25)**: Removido por decisão de produto. Ver **§12**.

**Original decision** (implemented, to be removed): Stop3 hibernation at VBAT ≤ 5.4 V.

---

## 12. Remove Deep Sleep — Critical Band Only (2026-06-25)

**Decision**: Eliminate `DeepSleepProtection` and `platform_sleep` Stop3 path. When
`battery` = `Critical` (VBAT ≤ 5.4 V):

1. Force `SPOTLIGHT` OFF every evaluation cycle (override `btn.power` toggle).
2. Remain in `BatteryEmergency` (or transition to `MainsPresent` if AC returns).
3. Keep MCU awake: 50 ms app loop, IO11 mains poll 1 s, UART heartbeat, LoRa
   telemetry per normal rules (including `battery_pct` = 0).
4. `led.battery` ON (critical ⊆ low band); other indicators per strict matrix.
5. Panic inhibited while `critical` (FR-026); `btn.power` load toggle inhibited.

**Rationale**: Product no longer needs ultra-low-power hibernation. Continuous
diagnostics and fleet telemetry at critical voltage outweigh sleep current savings.
Load forced OFF still protects the pack from deep discharge while lamps were on.

**Alternatives considered**:

- *Keep deep sleep*: rejected — stakeholder decision.
- *MCU shutdown without wake source*: loses mains detection without hardware reset.
- *Allow lamps on in critical*: rejected — safety / pack protection.

**Implement scope** (Phase 7): remove `OPERATING_MODE_DEEP_SLEEP`, `sleep_requested`,
`platform_sleep_*` usage from `main.c`; simplify `luminaire_sm.c`; drop `deep_sleep`
param from `button_policy` (replace with `critical` band check); update UART
(`mode=sleep` removed); amend constitution v2.2.0 (remove deep-sleep LED exception).

**Constitution gate**: `/speckit-constitution` v2.2.0 MUST run before implement.

---

## 5. GPIO Polarity

**Decision** (from schematic topology — confirm on bench):

| Signal | IO | Active level | Notes |
|---|---|---|---|
| `SPOTLIGHT.EN` | IO14 | **HIGH** = lamps ON | N-ch MOSFET Q5 (JSM80N03D) gate drive via R24 |
| `LED.STATUS/BATTERY/LOAD` | IO4/5/7 | **HIGH** = LED ON | BC817 NPN low-side switch |
| `BTN.POWER` | IO15 | **LOW** = pressed | Pull-up R22 to +3V3 |
| `BTN.TEST` | IO9 | **LOW** = pressed | Pull-up R23 to +3V3 |

**Rationale**: Tactile switches tie to GND; pull-ups on R22/R23. Indicator transistors
are low-side switches — GPIO high turns LED on.

**Alternatives considered**: Inverted logic in driver layer only if bench proves
otherwise; `board_gpio` centralizes polarity.

---

## 6. LoRa Telemetry (P3 — active, LoRa P2P)

**Decision**: Implement P3 as **raw LoRa P2P** uplink, byte-compatible with the
`ra08h-dp-comm` gateway. Radio params: 915 MHz, BW 500 kHz, SF7, CR 4/5, 22 dBm,
preamble 8, CRC on, IQ off, TX timeout 3000 ms. On-air frame =
`crypt([checksum, payload])` with `checksum_calc` (two's complement) and `crypt`
(bitwise NOT), copied verbatim from the gateway. Payload = **4 bytes** v1.1
`[product_id, status_flags, battery_pct, mains_rail]` (5 bytes on-air with checksum).
Full contract in [`contracts/telemetry-lora.md`](./contracts/telemetry-lora.md);
gateway decode in [`contracts/gateway-decode-v11.md`](./contracts/gateway-decode-v11.md).

**Triggers**: on-change (mode/band/load/mains/**LEDs**/**mains_rail** ≥2 steps) +
(satisfies SC-005 ≤ 60 s) + 15 min heartbeat (FR-019). Telemetry continues in
`critical` band (load off, `battery_pct` = 0). Failed
TX never blocks emergency operation and does **not** reset the MCU (the gateway
bridge resets on TxDone; dp-lumen must not).

**Battery percentage**: linear `clamp_0_100((vbat_mv - 5400) * 100 / 1300)`
(5.4 V = 0 %, 6.7 V = 100 %). Pure `battery_pct_from_mv()`, host-tested. Accepted as
a lead-acid approximation for fleet monitoring.

---

## 6b. RF antenna switch GPIO

**Decision**: Drive the RA-08H module antenna switch using the reference pins from
`ra08h-dp-comm` `inc/lora_config.h`: `CONFIG_LORA_RFSW_CTRL` = `GPIOD`/`PIN_11`,
`CONFIG_LORA_RFSW_VDD` = `GPIOA`/`PIN_10`.

**Rationale**: These are module-internal antenna-switch controls used by the SX126x
board driver, not application I/O. They are not in the constitution GPIO table and do
not collide with app pins (IO4/5/7/8/9/11/14/15, IO2, RSTN). The same RA-08H module
is used by `ra08h-dp-comm`, where these pins are proven.

**Action for implement**: Confirm against the dp-lumen schematic before flashing;
keep the values in a `lora_config.h` mirrored from the reference.

---

## 6c. Build & flashing toolchain (parity with ra08h-dp-comm)

**Decision**: Build the device firmware with the **Tremo SDK Makefile** at
`sdk/ra08h-dp-lumen/` (`TREMO_SDK_PATH`, default `/sdk` in the devcontainer), adding
the LoRa SDK sources (`lora/system`, `lora/system/crypto`, `lora/radio/sx126x`,
`lora/driver`), include paths, `-DUSE_MODEM_LORA -DREGION_CN470`, and `libcrypto.a`.
Provide a `.devcontainer` (image `ra08h-env`) and `julynx.project-actions` status-bar
buttons (Build/Clean/Flash/Monitor) mirrored in `.vscode/tasks.json`.

**Rationale**: Reuses the user's preferred `ra08h-dp-comm` flashing workflow exactly.
`make flash` uses `common.mk` with `SERIAL_PORT`/`SERIAL_BAUDRATE`. The host CMake
stub + unit tests stay separate (logic/codec validation without hardware).

**Monitor baud**: 115200 (dp-lumen diag UART per `platform_uart.c`), unlike the
reference's 9600.

**Alternatives considered**:
- *Keep only the `RA08H_SDK_PATH` wrapper scripts*: works but lacks the requested
  one-click buttons and reproducible devcontainer.

---

## 7. Main Loop Architecture

**Decision**: **50 ms periodic tick** (timer interrupt or SDK soft-timer) driving:
ADC sample → domain `luminaire_sm_tick()` → GPIO/LED update → UART diag on change.

**Rationale**: Matches debounce window (50 ms); simple enough for single-core MCU;
keeps callbacks thin per AGENTS.md.

**Alternatives considered**:
- *Fully event-driven EXTI only*: misses periodic battery band evaluation and
  heartbeat timing for future P3.

---

## 8. Panic (ra08h-panic port — US4)

**Reference**: `git@github.com:diponto/ra08h-panic.git` (clone to `vendor/ra08h-panic`;
see [vendor/ra08h-panic/PORT_MAP.md](../../vendor/ra08h-panic/PORT_MAP.md)). Provisional
decisions below apply until the reference tree is diffed; adjust in `/speckit-implement`
if the reference differs.

### 8a. Trigger and gesture

**Decision**: **Long-press** on `btn.power` (IO15) for **≥ 3000 ms** while
`OperatingMode` = `BatteryEmergency` triggers panic **active**. Short press (< 3 s)
remains **lamp toggle only** (US1 — unchanged debounce 50 ms on edge).

**Cancel**: Long-press ≥ 3 s again while panic active **or** automatic clear after
**5 min** (`PANIC_AUTO_CLEAR_MS = 300000`).

**Inhibited when**:

- `MainsPresent` — `btn.power` ignored for lamp (US2); panic gesture not armed
- `battery` = `Critical` (VBAT ≤ 5.4 V) — panic gesture not armed; load forced OFF

**Rationale**: Reuses the only user-facing button in battery mode without altering
`button_policy` short-press semantics. Matches typical standalone panic-button firmware
(long activation vs accidental press). Validate hold time against `ra08h-panic` after clone.

**Alternatives considered**:

- *Dedicated panic-only button*: no extra GPIO on dp-lumen schematic.
- *Double-press power*: conflicts with rapid lamp toggling.
- *btn.test long-press on mains*: deferred; can add in US4b if reference requires.

### 8b. Panic state machine

**Decision**: Three visible states:

| State | Description |
|---|---|
| `PanicIdle` | No active panic alert |
| `PanicActive` | Panic alert latched; LoRa repeat active |
| `PanicCooldown` | Optional 30 s after clear before re-arm (anti-spam) |

Transitions: `Idle` → `Active` (long-press); `Active` → `Idle` (cancel or timeout);
`Active` → `Cooldown` → `Idle` (optional, if reference uses cooldown).

Pure module: `components/domain/panic_sm.c` (host unit-tested).

### 8c. LoRa payload (Option A — extend telemetry)

**Decision**: **Do not** add a second on-air frame. Set **`status_flags` bit2 = 1**
(`panic_active`) in the existing 3-byte payload (`product_id` still provisional `4`).
Bits 3–7 remain reserved.

**On trigger**: immediate uplink (panic priority). **While active**: repeat every
**30 s** (`PANIC_REPEAT_MS = 30000`) in addition to the 15 min fleet heartbeat.

**Rationale**: Wire-compatible with `ra08h-dp-comm` framing (4-byte crypt frame);
gateway/backend only needs to decode bit2. Avoids coordinated new `product_id` unless
reference uses a distinct id (then revisit in implement).

**Alternatives considered**:

- *Separate `product_id` / panic frame (Option B)*: rejected unless reference is
  incompatible; higher gateway change cost.

### 8d. TX arbitration (shared radio)

**Decision**: Single TX queue in `lora_radio`:

1. **Panic** (immediate or 30 s repeat)
2. Telemetry **on-change**
3. Telemetry **heartbeat** (15 min)

Panic MUST NOT block `luminaire_sm` or lamp outputs. Failed panic TX retries on next
30 s slot without resetting MCU.

### 8e. Local indication

**Decision**: While `PanicActive`, blink `led.status` at 1 Hz (indicator only).
**Do not** assert `SPOTLIGHT.EN` (IO14) from panic — emergency lamp rules stay in
`luminaire_sm`.

### 8f. Critical band (replaces deep sleep)

**Decision**: While `battery` = `Critical`, force `PanicIdle` semantics for load only;
panic repeat continues normal rules except panic trigger inhibited (FR-026). No MCU sleep.

### 8g. UART diagnostics

Extend UART diag line: `panic=idle|active|cooldown` (FR-021 extension). No secrets on UART.

### 8h. Validation after clone

**Validated 2026-06-25** against `ra08h-panic` reference (`main.c`, `app.c`).

| Topic | Reference (`ra08h-panic`) | dp-lumen US4 decision |
|---|---|---|
| Trigger | GPIO wake on **falling edge**; read btn at boot | **Long-press ≥ 3 s** on `btn.power` in battery mode |
| Payload | 8 B chip ID + type + batt + btn bytes (11–14 B) | **3-byte** `[product_id, status_flags, battery_pct]` + **bit2** |
| TX pattern | **Single** TX then **MCU reset** | Immediate + **30 s repeat**; **no reset** |
| Sleep | Stop3 when all buttons released at boot | **Removed** — critical band only (§12) |
| Long-press / cancel | **None** | Long-press cancel + **5 min** auto-clear |
| Repeat interval | N/A (one shot) | **30 s** while active |

**Conclusion**: Reference is a **standalone panic-button transmitter** (wake → TX → reset), not a
continuous emergency luminaire. dp-lumen **preserves US1–US3** and maps reference **intent**
(button-activated LoRa alert with battery context) onto the fleet telemetry contract. Provisional
decisions in §8a–§8g remain valid for implement; see
[vendor/ra08h-panic/PORT_MAP.md](../../vendor/ra08h-panic/PORT_MAP.md) semantic mapping.

**Open**: Confirm with product owner that long-press + bit2 is acceptable vs literal reference
(one-shot extended payload). Gateway already decodes 3-byte frame; bit2 is the chosen integration.

---

## 9. Battery Absent Detection & ADC Bench Calibration (US6)

**Decision**: Introduce `BatteryBand.Absent` when `V_BATT_ADC` is outside the valid
range for an installed UP645 6V pack:

| Condition | Threshold | Rationale |
|---|---|---|
| Below pack minimum | `< 4.5 V` | Open J3 / floating low — not a connected SLA |
| Above pack maximum | `> 8.5 V` | Implausible for 6V chemistry with pack; charger coupling on open J3 may read 7.0–7.5 V with AC on — must not classify as absent |

Evaluate **before** Charged/Normal/Low/Critical bands in `battery_band_from_mv()`.

**Operational rules when `Absent`**:

- `led.load` OFF (never imply charged).
- `led.battery` OFF (low indicator only for real low band).
- Grid loss (`mains` → Absent): lamps **OFF** (no false emergency on invalid VBAT).
- Boot with mains present + absent battery: `MainsPresent`, lamps OFF.
- Boot with mains absent + absent battery: `BatteryEmergency` with lamps OFF (safe idle).
- Telemetry `battery_pct` = 0 when absent.

**Rationale**: Bench report showed `batt=charged` with J3 open — floating or charger
coupling on VBAT sense without pack. A dedicated absent band prevents false charged
state and auto-on emergency.

**Alternatives considered**:

- *Treat open J3 as Normal only*: fails FR-029 when reading drifts into charged band.
- *Hardware pull-down on VBAT divider*: requires schematic change — rejected without
  explicit hardware revision.
- *Single low threshold only*: insufficient when floating reads high via charger path.

**Mains ADC bench calibration**:

- Expose `mains_mv` and `vbat_mv` on every UART diag line (FR-032).
- Compare against multimeter at +12V rail and J3 terminals; target ±10 % (SC-012).
- **Mains enter/exit (bench 2026-06-25)**: `BOARD_ADC_MAINS_ENTER_MV` = 10000,
  `BOARD_ADC_MAINS_EXIT_MV` = 9000 — rail reads 10.6–11.3 V with AC on J1.
- If systematic offset > 10 %, add `adc_scale` / offset in platform config (not domain);
  document measured values in `implementation-notes.md` after first bench session.
- Confirm +12V rail reaches IO11 divider when AC is on J1 (not USB-only module power).

**GPIO bench validation**:

- Constitution §5: HIGH = LED ON, HIGH = `SPOTLIGHT.EN` ON — confirm on first QS-15.
- Indicator LEDs (IO4/5/7) are driven independently of `SPOTLIGHT.EN` (IO14) in
  firmware (`luminaire_sm_apply_outputs`). If physical indicator LEDs follow lamp
  load when only `SPOTLIGHT` toggles, investigate hardware return path
  (`SPOTLIGHT.GND` / load circuit) — not a state-machine bug.
- If inverted on bench, fix only in `board_gpio` / platform layer (centralized polarity).

**First-line UART timing**: Emit on first stable state within 2 s of boot (FR-033);
heartbeat re-emit every 10 s unchanged (existing `UART_DIAG_HEARTBEAT_MS`).

**Action for implement**: Run QS-13–QS-16 on hardware; refine absent thresholds if
charger coupling reads 6.5–7.0 V with J3 open (may need narrower charged window or
absent-high lowered after measurement).

---

## 10. ADC Pin Assignment (bench 2026-06-25 — confirmed)

**Decision**: Keep constitution mapping — `BOARD_GPIO_ADC_VBAT` = **IO8**,
`BOARD_GPIO_ADC_MAINS` = **IO11**. Do **not** swap pins.

**Evidence** (after Tremo ADC calibration + glitch filtering):

| UART field | Reading | Physical source |
|---|---|---|
| `vbat_mv` ~7381 | ~7.4 V | J3 battery (~6.9 V multimeter) on IO8 |
| `mains_mv` ~11253 | ~11.3 V | +12V rail on IO11 with AC at J1 |

An earlier session showed inverted labels with **uncalibrated** ADC (raw counts
×3.3V, zero glitches). A temporary IO11/IO8 swap made labels worse
(`mains_mv`=battery, `vbat_mv`=rail). Reverted.

**Why `batt=absent` with swapped mapping**: `vbat_mv` showed ~11253 (>8500 absent
high) while true battery (~7V) appeared under `mains_mv`.

**Why `mains=0` with correct mapping**: rail 10.6–11.3 V oscillated below old
enter threshold 11.0 V — fixed with enter 10.0 V / exit 9.0 V.

**After correct mapping + calibrated thresholds**: expect `mode=mains`, `mains=1`,
`batt=charged`, `led=100` with AC on J1 and battery ~6.9 V on J3 (green OFF on AC when charged).

---

## 11. Mains poll 1 s (IO11) — FR-036

**Decision**: `mains_present` derived exclusively from `rail_mv` on **IO11**
(`BOARD_GPIO_ADC_MAINS`), evaluated every **1000 ms**. Battery on **IO8**
(`battery_j3_mv`) sampled every **50 ms** (main loop tick).

**Rationale**: Bench request; reduces false transitions from rail oscillation
(10.6–11.3 V); aligns with UART heartbeat (1 s); keeps mode logic off IO11 while
UART label swap (`vbat_mv`/`mains_mv`) remains display-only.

**Thresholds** (unchanged): enter ≥ 10 V, exit ≤ 9 V on `rail_mv`; one stable
poll per second (`BOARD_ADC_MAINS_STABLE_MS` = 1000).

**Domain vs UART fields** (`board_adc_readings_t`):

| Field | Source | Use |
|---|---|---|
| `rail_mv` | IO11 physical | `mains_present` filter |
| `battery_j3_mv` | IO8 physical | `luminaire_sm`, telemetry |
| `vbat_mv` / `mains_mv` | Swapped labels | UART diag only |

**Alternatives considered**:

- *200 ms filter every 50 ms*: rejected — user requested 1 s IO11 check.
- *Swap pins in `board_pins.h`*: rejected — IO11=rail confirmed; swap is UART-only.

---

## 13. AC-only product variant (2026-06-25)

**Decision**: Firmware operates **only when mains is present** (`AC_DETECT` = 1). No
`BatteryEmergency` mode — grid loss enters `AcIdle` (`mode=idle` on UART):

| State | `AC_DETECT` | Lamps | Indicators | Buttons |
|---|---|---|---|---|
| `AcActive` | 1 | OFF default; ON while `btn.test` held | Per FR-005–007 | `btn.test` momentary; `btn.power` ignored |
| `AcIdle` | 0 | OFF (forced) | All OFF | Both ignored |

Battery ADC and LoRa telemetry **continue** in both states (fleet monitoring).
`battery` bands unchanged; indicator LEDs gated by AC presence.

**Rationale**: Product simplification — emergency auto-on and `btn.power` on battery
not required for this deployment. Reduces state machine and removes US1/US4 scope.

**Alternatives considered**:

- *Keep battery emergency*: rejected — stakeholder decision.
- *Disable MCU when AC off*: rejected — telemetry and diagnostics still useful on
  battery backup power.

**UART `mode` values**: `ac` (was `mains`) when active; `idle` (was `battery`) when
AC absent. Breaking change documented in [uart-diagnostics.md](./contracts/uart-diagnostics.md).

**Constitution gate**: v2.3.0 removes battery-only operating mode from Principle II.

**Implement scope** (Phase 10): collapse `luminaire_sm` to AC rules; remove
`OPERATING_MODE_BATTERY_EMERGENCY`; update tests QS-03/04/06/07/08; defer panic.

---

## 14. Tremo ADC mux channel mapping (2026-06-25)

**Decision**: `pin_to_adc_chan()` in `platform_init.c` maps:

| GPIO | KiCad | `adc_sample_chan_t` |
|---|---|---|
| IO11 (`BOARD_GPIO_ADC_MAINS`) | ADC_IN0 / +12V rail | `ADC_SAMPLE_CHAN_1` |
| IO8 (`BOARD_GPIO_ADC_VBAT`) | ADC_IN1 / J3 VBAT | `ADC_SAMPLE_CHAN_2` |

**Rationale**: Bench log showed ~12 V on IO8 path and ~6.7 V on IO11 path when J1 had
AC and battery installed — prior CHAN_1↔IO8 / CHAN_2↔IO11 assignment was inverted
relative to Tremo mux. Constitution GPIO pins unchanged; fix is platform-layer only.

**Alternatives**: Swap `board_pins.h` IO8/IO11 — rejected (schematic/netlist unchanged).

---

## 15. Supervisory loop — non-blocking core (2026-06-25)

**Problem (bench)**: LED stuck on first state; UART monitor frozen after first line;
buttons dead; removing AC from J1 does not update LEDs — symptoms of **main loop not
running** or **GPIO/ADC path blocked** by LoRa/boot TX.

**Decision**:

1. **Supervisory loop** (50 ms): every iteration MUST run, in order:
   `board_adc_sample` → debounce → `luminaire_sm_tick` → `luminaire_sm_apply_outputs`
   → `uart_diag_poll` → (optional) `lora_radio_process` → deferred telemetry enqueue.
2. **No boot-time LoRa TX** before entering `while (1)` — first telemetry only after
   at least one full loop iteration.
3. **LoRa is best-effort**: `lora_radio_send` returns immediately; `Radio.IrqProcess()`
   each tick; TX busy MUST NOT skip ADC/GPIO/UART.
4. **Liveness**: UART heartbeat (~1 s) continues even when state unchanged (FR-033);
   used as QS-19 loop-health check.
5. Optional: **IWDG** or loop-stall counter in diag (Phase 11 implement if needed).

**Rationale**: Product requires continuous AC/mains/button/LED updates; fleet TX is
secondary. Blocking or pre-loop TX can starve IRQ processing and leave outputs frozen.

**Alternatives considered**:

- *Remove LoRa from MVP loop*: rejected — P3 active; isolate instead.
- *Synchronous TX wait*: rejected — violates real-time supervision.

---

---

## 16. Emergency mode restoration (2026-06-25)

**Decision**: Revert AC-only (§13). Restore `BatteryEmergency` operating mode;
UART `mode=ac` / `mode=battery`; auto-on on grid loss (user confirmed).

| State | `AC_DETECT` | Lamps | Indicators | Buttons |
|---|---|---|---|---|
| `AcActive` | 1 | OFF default; ON while `btn.test` held | status ON; batt/load per band | test momentary; power ignored |
| `BatteryEmergency` | 0 | ON at entry (auto-on); toggle via power | status OFF; batt/load per band | power toggle; test ignored |

**Rationale**: Product is emergency luminaire — battery operation with auto-on is
required. Phase 10 AC-only was a temporary simplification.

**ADC_IN0**: IO11, poll 1 s (FR-036); `mains_present` ≥ ~10 V on +12V rail.

**Auto-on edge case**: If grid lost while `btn.test` held, load OFF (momentary test ends).

**Critical band**: load OFF in battery; `btn.power` ignored.

**Alternatives**: Keep AC-only — rejected by stakeholder (2026-06-25).

**Constitution gate**: v2.4.0 restores Principle II dual-mode rules.

**Implement scope** (Phase 12): `OPERATING_MODE_BATTERY_EMERGENCY`; restore
`button_policy` power accept; UART `mode=battery`; update tests QS-03–06.

---

## 17. Mains loss freeze / status LED stuck (2026-06-25)

**Problem (bench)**: After pressing buttons and removing AC (J1), firmware appears
frozen; lamps stay ON; `led.status` stays ON (should OFF in battery mode). User
reported "modo download" — likely **battery mode** or UART silence, not bootloader.

**Root cause (code review)**: `update_mains_filter()` in `board_adc.c` returns early
when `rail_mv < BOARD_ADC_MIN_VALID_MV` (500 mV). After AC removal the +12V rail
decays to ~0 V; readings are **discarded** and `mains_present` stays cached `true`.
Device never enters `BatteryEmergency` → `led.status` remains ON. If `btn.test` was
held, lamps stay ON while mode logic appears stuck.

**Decision**:

1. Treat `rail_mv < MIN_VALID` as **mains absent** (`candidate = false`), not ignore.
2. Keep hysteresis for valid readings (enter 10 V / exit 9 V).
3. On `mains_present` edge 1→0, suppress LoRa telemetry TX for ~2 s (brownout guard).
4. Optional: `board_adc_force_mains_poll()` when `rail_mv` drops below exit threshold.

**Rationale**: Zero rail = no grid; ignoring the sample prevents US1 transition and
violates FR-005 (`led.status` OFF in battery). Matches constitution v2.4.0.

**Alternatives considered**:

- *Faster 50 ms mains poll*: rejected — FR-036 requires 1 s; use forced poll on edge.
- *Disable LoRa in battery*: rejected — US3 telemetry still required.

**Implement scope** (Phase 13): fix `board_adc.c` filter; `main.c` LoRa guard;
FR-040/041; QS-20 bench.

---

## 18. LoRa payload v1.1 — legacy `app.c` mapping (2026-06-25)

**Decision**: Extend P2P payload to **4 bytes** (5 on-air) for `ra08h-dp-comm`:
LED flags in `status_flags` bits 3–5, `mode_battery` bit 6, `mains_rail` byte 3.
Keep `checksum_calc` + `crypt` unchanged.

**Legacy reference** (Andre Lopes `app.c`, 2023): 8 B `ChipId` + `BTN_TYPE` + battery +
buttons; `hw_reset()` after TX — **not** adopted.

| Legacy | dp-lumen v1.1 |
|---|---|
| `ChipId[8]` | Future v2 (not in v1.1) |
| `BTN_TYPE` | `product_id = 4` |
| `battery_sensor` | `battery_pct` |
| `btn0` | `load_on` bit (partial) |
| — | `led_status` / `led_battery` / `led_load` bits |
| — | `mains_rail` from IO11 +12V sense |

**Rationale**: Fleet gateway already decodes dp-lumen framing; v1.1 adds installer-
visible LED state and rail voltage without legacy ChipId frame size.

**Gateway**: requires `PAYLOAD_LEN = 4` — see `contracts/gateway-decode-v11.md`.

---

## 19. Phantom VBAT / Coupled Absent (Phase 16 — 2026-06-25)

**Decision**: Extend `battery_band_classify()` with `mains_present`. When mains is
present and `bateria_mv` is in the **coupled-absent** window, classify as
`Absent` **before** Charged/Normal/Low/Critical — even though the raw voltage
falls inside the valid SLA range.

| Constant | Provisional value | Rationale |
|---|---|---|
| `BATTERY_MV_COUPLED_ABSENT_MIN` | 6000 mV | Bench reports ~6.0 V on open J3 without pack (user + QS-13) |
| `BATTERY_MV_COUPLED_ABSENT_HIGH_MAX` | 6699 mV (`CHARGED − 1`) | Do not overlap charged band — avoids 7.0–7.2 V flap with real pack on AC |

**Rule** (evaluated after hard absent `< 4.5 V` / `> 8.5 V`):

```text
if mains_present && vbat_mv in [6000, 6699] mV → absent
```

Without mains, the same voltage follows normal band logic (real pack in emergency).

**Operational effect when coupled absent**:

- `led.load` OFF on AC (FR-029).
- `battery_pct` = 0 in LoRa/UART interpretation.
- Grid loss while still reading phantom on AC: no false auto-on from `charged`/`normal`
  while `mains=1`; after mains absent, re-classify without coupled rule.

**Bench matrix** (fill measured values in `implementation-notes.md`):

| Scenario | Expected `batt` | `vbat_mv` (UART) — measure |
|---|---|---|
| J3 open, AC on | `absent` | ~6000–7200 (coupled) |
| J3 open, AC off | `absent` if `< 4.5 V` or coupled high; else verify | TBD |
| Pack UP645 ~6.0 V, AC on | `normal`/`low` if `< 6000 mV`; may read `absent` if ≥ 6000 mV on AC (trade-off) | TBD |
| Pack charged ≥ 6.7 V, AC on | `charged` if `vbat_mv` > 7200 mV; else `absent` until bench refines | TBD |
| Pack defective ~6 V, AC off | `normal`/`low` | TBD |

**Alternatives rejected** (see plan Phase 16):

- *Narrow charged only*: does not fix ~6 V phantom in `normal`.
- *Hardware pull-down on sense*: PCB revision — not this slice.
- *Impedance sag test*: phase 2 if bench shows overlap.

**Action**: Re-run QS-13, QS-06, QS-09 after flash; refine `COUPLED_*` if multimeter
vs UART shows systematic offset.

---

## 20. Battery presence — current sense & sag test (hardware analysis)

**Decision (2026-06-25)**: dp-lumen **v0.0.1** has **no** current-measurement path to the
MCU — only **IO8** (+VBAT) and **IO11** (+12V). Phantom ~6 V on open J3 is charger
coupling on the sense divider, not readable as charge current.

**Full analysis** (shunt placement, SPOTLIGHT sag safety, QS-21 bench):
[`hardware-battery-presence.md`](./hardware-battery-presence.md).

**Summary**:

| Approach | v0.0.1 | Notes |
|---|---|---|
| Charge-current shunt + ADC | **No** | Best fix for v0.0.2 — series LM317 → +VBAT |
| Mechanical J3 detect | **No** | Most robust long-term |
| Active sag via `SPOTLIGHT` | GPIO only | **Bench-gated** (QS-21); do not ship until netlist + ΔV matrix OK |
| Firmware `COUPLED_ABSENT` | **Yes** | Heuristic only; fails if phantom ≥ 6.7 V |

**Backlog**: I-19 hardware shunt; I-20 QS-21 sag validation — **deferred** (no PCB revision planned); Phase 17 firmware stability implemented without sag path.

---

## 21. Post-power reset stability — IWDG and boot grace (Phase 17)

**Trigger (2026-06-25)**: Bench logs show `reset_reason=iwdg` (`rst_sr=0x60`) after
power-on; lamps flash briefly then device reboots. UART heartbeats often reach `stage=end`
(intermittent reset, not permanent loop stall).

### Evidence

| Signal | Observation | Interpretation |
|---|---|---|
| `reset_reason=iwdg` | Repeated `DP-LUMEN BOOT` lines | Internal watchdog expired without reload (was ~8 s; Phase 19 → ~32 s) |
| Brief lamp ON | GPIO defaults LOW until `luminaire_sm_apply_outputs()` | Load spike + reset recycles outputs |
| `mode=mains` after warm-up | Phase 16 `board_adc_boot_warmup()` | False battery-on-boot mitigated |
| `vbat_mv` ~6.9–7.2 V, J3 open | `batt` charged/absent oscillation | Phantom J3 — not primary reset cause |

### Boot sequence (firmware)

```text
platform_init → GPIO/ADC → lora_radio_init → [feed WDT]
board_adc_boot_warmup → [feed WDT] → luminaire_sm_init → apply_outputs → [feed WDT]
platform_watchdog_init() → while(1) 50 ms loop → platform_watchdog_feed()
```

**Decision D1 — Safe IWDG**: Start IWDG immediately before main loop; call
`platform_watchdog_feed()` after `lora_radio_init`, `board_adc_boot_warmup`, and first
`luminaire_sm_apply_outputs`. Timeout **~32 s** (`reload 0xFFF`, prescaler 256) as of
Phase 19; was ~8 s (`0x3FF`) in Phase 17.

**Decision D1b — IRQ root cause (Phase 19)**: `tremo_it.c` lacked `LORA_IRQHandler` and
`RTC_IRQHandler` → `RadioOnDioIrq` / `RtcOnIrq` never ran → first LoRa TX after boot
suppress could block in `SX126xWaitOnBusy` without WDT feed → `reset_reason=iwdg` at
`tick≈1195` / `telem_sup≈5`.

**Decision D2 — Boot grace**: For `LUMINAIRE_BOOT_GRACE_TICKS` (100 × 50 ms = **5 s**)
after reset, `SPOTLIGHT` MUST remain OFF even in `BatteryEmergency`. Indicators and UART
follow SM; `btn.test` / `btn.power` lamp actions blocked. After grace expires, FR-012b
auto-on applies if still in battery mode without absent/critical.

**Decision D4 — ADC spin**: `platform_adc_read()` feeds WDT every 16K iterations while
waiting for EOC (avoids long busy-wait without reload).

### Ranked hypotheses (firmware scope)

| # | Hypothesis | Fix |
|---|---|---|
| H1 | Init/loop > 8 s without WDT feed | D1 + D4 |
| H2 | SPOTLIGHT ON at boot → brownout | D2 boot grace |
| H3 | LoRa TX brownout at 14 dBm | Keep 14 dBm; existing boot TX suppress 60 s |
| H4 | `Radio.IrqProcess` blocks loop | IRQ vectors + bounded BUSY/SPI waits (§23) |
| H5 | Phantom J3 oscillation | Phase 16 coupled absent — hardware deferred |
| H6 | Missing LoRa/RTC IRQ | `LORA_IRQHandler` + `RTC_IRQHandler` in `tremo_it.c` (Phase 19) |

**Bench**: QS-22 — 5 min AC on J1, zero or rare `iwdg`/`bor`; no lamp flash first 5 s.

**Deferred**: QS-21 sag bench, I-19 shunt, I-20 sag firmware — product will not revise PCB soon.

---

No `NEEDS CLARIFICATION` remains for planning. Open hardware confirmations (not blockers):
RF-switch pins vs schematic, final `product_id`, battery% curve vs measured SOC,
absent-band thresholds after first bench with charger coupling.
**Panic gesture**: validated against reference — dp-lumen uses adapted long-press/bit2 model (§8.8).

---

## 22. Battery health via discharge time (Phase 18)

**Problem**: On AC, `vbat_mv` is unreliable (phantom J3, §19–20). v0.0.1 has no charge-current
sense. Fleet cannot know pack SOC/SOH from voltage alone while charging.

**Decision**: Passive **discharge session** monitoring when `mode=battery` **and** `load=on`
(real lamp load). Metrics:

| Metric | Description |
|---|---|
| `t_to_low_sec` | Time under load until `BATTERY_BAND_LOW` (≤ 5.8 V) |
| `slope_mv_per_min` | dV/dt over rolling 5 min window |
| `soh_pct` | `100 × t_to_low / baseline_t_to_low` (first valid session sets baseline) |

**Provisional thresholds** (calibrate QS-24):

- `T_NOM_SEC` = 1800 (30 min) — good UP645 @ lamp load
- `T_MIN_SEC` = 600 (10 min) — replace candidate
- Lamp load ~400–500 mA estimated (2× LED @ 6 V, schematic); no shunt — estimate only

**Persistence** (`battery_health_store`, flash page `0x0801F000`):

- Schema `BHS1` v1, CRC16, ring of 8 sessions, `baseline_t_to_low_sec`
- Tremo API: `flash_erase_page` + `flash_program_bytes` ([`tremo_flash.h`](/sdk/drivers/peripheral/inc/tremo_flash.h))

**LoRa v1.2 encoding** (wire-compatible 4-byte payload):

- AC: byte 3 = `mains_rail` (unchanged)
- Battery: byte 3 = `battery_soh_pct` (255 = unknown)
- `status_flags` bit 7 (`0x80`) = health session-end uplink

**UART**: `health=`, `soh=`, `t_low=`, `slope=` appended to diagnostic line.

**Alternatives rejected**:

- *AC sag pulse* (QS-21): phantom J3 — deferred
- *Forced discharge on AC*: brownout / FR-012a violation
- *Coulomb counting*: no current ADC on v0.0.1

---

## 23. Operational reliability hardening — zero unplanned reset (Phase 19)

**Trigger (2026-06-25)**: Soak logs show healthy loop (`stage=end`, `lora_busy=0`) until
`telem_sup` reaches ~0 (~60 s post-boot); then `reset_reason=iwdg` without prior `stall`.

### Root cause (confirmed)

| Layer | Defect | Effect |
|---|---|---|
| `tremo_it.c` | No `LORA_IRQHandler` / `RTC_IRQHandler` | TX done / RTC timeout never processed |
| SDK `sx1262-board.c` | Infinite `while (BUSY)` / SPI spin | Blocks main loop inside `Radio.Send` |
| IWDG | Feed only at loop end during block | Timeout fires mid-telemetry |

### Decisions

**D1 — Mandatory IRQ vectors** (FR-050): Implement handlers per SDK pingpong example.

**D2 — Bounded peripheral waits** (FR-051): Fork `components/connectivity/sx1262-board.c`
with spin limits + `platform_watchdog_feed()` every 16K iterations.

**D3 — Central WDT feed policy** (FR-049, FR-052):

```text
Arm: before while(1)
Per tick: feed at start + end
Long ops: lora_process, lora_send, flash erase/program, adc EOC, sx1262 busy/spi
Timeout: prescaler 256, reload 0xFFF (~32 s)
```

**D4 — Build profiles** (FR-053):

| Profile | Macros | Use |
|---|---|---|
| `release` (default) | `DP_LUMEN_MONITOR_LOG`, no `DP_LUMEN_LOOP_DEBUG` | Fleet flash, CI size gate |
| `bench` | + `DP_LUMEN_LOOP_DEBUG` | Stall/LoRa stage DBG |

**D5 — LoRa TX watchdog** (FR-054): `lora_radio_busy` clears after 3 s; supervision continues.

**D6 — Fault handlers**: `HardFault_Handler` triggers `NVIC_SystemReset()` instead of
infinite hang (masks real fault as `iwdg`).

**D7 — Memory budget** (SC-015): Release image `text ≤ 30 KB`, `bss ≤ 5 KB`; primary lever
is disabling `LOOP_DEBUG` in release (saves snprintf paths + DBG strings).

### Bench

- **QS-25**: 30 min AC soak × 3 runs — zero `iwdg`/`bor`, gateway frame after ~60 s.
- **QS-26**: CI `scripts/check-firmware-size.sh` after release build.

### Alternatives rejected

- *Disable IWDG*: removes safety net for real stalls.
- *Synchronous LoRa TX in init*: violates FR-039; brownout risk.
- *Strip all UART strings for size*: harms field diagnosis — prefer profile split only.
