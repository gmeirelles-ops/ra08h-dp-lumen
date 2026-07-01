# Contract: LoRa Telemetry (Active — LoRa P2P uplink)

**Feature**: `001-emergency-luminaire-firmware`  
**Status**: **ACTIVE (P3)** — payload **v1.2** (4-byte logical payload; v1.1 compatible)  
**User story**: US3 — Fleet LoRa telemetry  
**Gateway**: `ra08h-dp-comm` — see [gateway-decode-v11.md](./gateway-decode-v11.md)

## Purpose

Uplink-only telemetry over **raw LoRa P2P** (no LoRaWAN). Wire-compatible framing
with `ra08h-dp-comm`: `checksum_calc` + `crypt` (bitwise NOT). **No downlink** (FR-020).

## Radio parameters

| Parameter | Value |
|---|---|
| Frequency | **923.5 MHz** (`LORA_RF_FREQUENCY_HZ = 923500000`) — bench; was 915 MHz |
| Modem | `MODEM_LORA` |
| TX power | 22 dBm (contract); **14 dBm in firmware** until PSU bench OK |
| Bandwidth | 500 kHz (`LORA_BANDWIDTH = 2`) |
| Spreading factor | SF7 |
| Coding rate | 4/5 |
| Preamble | 8 |
| TX timeout | 3000 ms |

## Application payload v1.2

Fixed **4-byte** payload (`PAYLOAD_LEN = 4`):

| Offset | Field | Description |
|---|---|---|
| 0 | `product_id` | Provisional **`4`** (dp-lumen) |
| 1 | `status_flags` | See bit map below |
| 2 | `battery_pct` | 0–100 % from VBAT (5.4 V → 0 %, 6.7 V → 100 %) |
| 3 | `mains_rail` **or** `battery_soh_pct` | **AC**: encoded +12V rail (IO11). **Battery**: SOH 0–100; `255` = unknown |

### `status_flags` (byte 1)

| Bit | Name | Source |
|---|---|---|
| 0 | `mains_present` | Mains filter / `state.mains` |
| 1 | `load_on` | `SPOTLIGHT.EN` / `state.load` |
| 2 | `panic_active` | US4 (reserved; `0` until panic port) |
| 3 | `led_status` | Blue status LED (IO4) |
| 4 | `led_battery` | Red low-battery LED (IO5) |
| 5 | `led_load` | Green LED (IO7): **charging proxy** on AC (ON until charged); **charged** on battery mode |
| 6 | `mode_battery` | `1` = battery-emergency mode |
| 7 | `health_session` | `1` = uplink triggered by discharge session end (FR-047) |

### Byte 3 dual encoding (v1.2)

```text
if mode_battery (flag bit 6):
    byte3 = battery_soh_pct    // 0–100; 255 = unknown
else:
    byte3 = mains_rail         // as v1.1
```

> **Superseded (firmware ≥ 003)**: In battery-emergency mode, byte 3 is now
> `vbat_encoded` (not SOH); flag bit 7 is `discharge_session_end`. Base **3800 mV**
> (v1.4) — see [telemetry-lora-v14.md](../../003-battery-band-thresholds/contracts/telemetry-lora-v14.md).
> v1.3 base 5400 mV: [telemetry-lora-v13.md](../../002-battery-adc-discharge-monitor/contracts/telemetry-lora-v13.md).

### `mains_rail` encoding (AC mode only)

```text
mains_rail = clamp( (mains_mv - 8000) / 16, 0, 255 )   when mains_present
mains_rail = 0                                         when mains absent
```

Decode: `mains_mv ≈ 8000 + mains_rail * 16` mV (±16 mV).

**Note**: `mains_mv` is the **+12V sense rail** (ADC IO11), not AC voltage at J1.

### v1.0 compatibility

Gateways expecting **3-byte** payload still decode bytes 0–2; byte 3 and flags bits
3–6 are ignored until [gateway-decode-v11.md](./gateway-decode-v11.md) is deployed.

## On-air frame

```text
OTA = crypt( [checksum] ++ payload[0..3] )   // 5 bytes total on-air
```

1. `checksum = checksum_calc(payload, 4)`
2. `frame[0] = checksum`, `frame[1..4] = payload`
3. `crypt(frame, 5)`
4. `Radio.Send(frame, 5)`

## Transmission triggers

1. **On change**: mode, battery band, load, mains, **any LED flag**, or `mains_rail`
   changes by ≥ **2** steps (~32 mV).
2. **Heartbeat**: every **15 min** (FR-019).
3. **Discharge session end**: immediate uplink when a valid discharge session completes
   (`health_session` bit set; byte 3 = `soh_pct` in battery mode).
4. Failed TX MUST NOT reset MCU or block emergency operation.

## Legacy `app.c` mapping (reference firmware)

| Legacy field | dp-lumen v1.1 |
|---|---|
| `ChipId[8]` | Not sent (future v2) |
| `BTN_TYPE` | `product_id = 4` |
| `battery_sensor` | `battery_pct` |
| `btn0` | Partial: `load_on` bit |
| LEDs | `status_flags` bits 3–5 |
| AC / rail | `mains_present` + `mains_rail` |
| `hw_reset()` after TX | **Not used** |

## Implementation

- `components/domain/telemetry.c` — snapshot + change detection
- `components/protocol/telemetry_codec.c` — encode/decode helpers
- `components/connectivity/lora_radio.c` — radio TX
