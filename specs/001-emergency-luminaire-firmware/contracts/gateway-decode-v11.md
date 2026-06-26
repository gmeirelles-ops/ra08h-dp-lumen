# Gateway decode guide — telemetry v1.1 (ra08h-dp-comm)

**Audience**: Maintainer of `git@github.com:diponto/ra08h-dp-comm.git`  
**Device**: dp-lumen (`product_id = 4`)  
**Contract**: [telemetry-lora.md](./telemetry-lora.md)

## Radio frequency (must match dp-lumen)

Bench channel **923.5 MHz** — avoids legacy fleet traffic at 915 MHz.

In gateway `src/app.c`, set the same value as dp-lumen `LORA_RF_FREQUENCY_HZ`:

```c
#define RF_FREQUENCY  (923500000)   // Hz — was 915000000
```

Rebuild and flash **both** nodes. BW/SF/CR/preamble unchanged (500 kHz, SF7, 4/5, 8).

## Required gateway changes

The stock `ra08h-dp-comm` `app.c` is a **transparent relay**: it verifies
checksum + `crypt` inverse on whatever frame length arrives and forwards the raw
payload as Base64 (+ RSSI). **No firmware change is required** for v1.1 reception
(5-byte on-air → 4-byte payload). Decode on the host with
`python3 scripts/decode-gateway-line.py`.

Optional: add structured `printf` in `OnRxDone` (see script output format) or
extend backend to parse 4-byte payloads.

If implementing a custom decoder (not the stock relay):

1. Set `PAYLOAD_LEN` from **3** to **4** when on-air frame length after `crypt` is **5 bytes**
   (or accept both 4- and 5-byte frames during migration).
2. After `crypt` inverse and checksum verify, read:

| Index | Field |
|---|---|
| `payload[0]` | `product_id` (expect `4`) |
| `payload[1]` | `status_flags` |
| `payload[2]` | `battery_pct` |
| `payload[3]` | `mains_rail` |

## `status_flags` decode (C example)

```c
bool mains_present = flags & 0x01;
bool load_on       = flags & 0x02;
bool panic_active  = flags & 0x04;
bool led_status    = flags & 0x08;
bool led_battery   = flags & 0x10;
bool led_load      = flags & 0x20;
bool mode_battery  = flags & 0x40;
```

## `mains_rail` decode

```c
uint32_t mains_mv = 0;
if (mains_present && mains_rail > 0) {
    mains_mv = 8000u + (uint32_t)mains_rail * 16u;
}
```

## UART forward suggestion

Extend gateway UART JSON/text to include:

- `led_status`, `led_battery`, `led_load`
- `mode_battery`
- `mains_mv` (decoded)
- Existing: `product_id`, `battery_pct`, `load_on`, `mains_present`

## Migration

| On-air length | Payload | Action |
|---|---|---|
| 4 bytes | v1.0 (3 B) | Legacy decode; ignore byte 3 |
| 5 bytes | v1.1 (4 B) | Full decode per this guide |

No change to `checksum_calc` or `crypt` algorithms.

## Host decode (QS-09)

```bash
# One line pasted from gateway UART
python3 scripts/decode-gateway-line.py 'BASE64_LINE_HERE'

# Live gateway serial (default 9600 baud)
python3 scripts/decode-gateway-line.py --serial /dev/ttyUSB1

# Golden vectors (no hardware)
python3 scripts/decode-gateway-line.py --self-test
```

Example output:

```text
DP-LUMEN-GW id=4 ver=v1.1 mains=1 load=0 panic=0 pct=100 led_s=1 led_b=0 led_l=1 mode_bat=0 mains_rail=187 mains_mv=10992 rssi=-72 flags=0x29
LEGACY-GW ver=legacy chip_id=12088eac0132b2c2 btn_type=1 battery_raw=88 btns=[1,1,1,1] rssi=-67
```

Legacy layout (Andre Lopes `app.c`, 2023): `ChipId[8]` + `BTN_TYPE` + `battery_raw` +
`btn0..btn3` (10–14 payload bytes). Auto-detected when payload length ≥ 10.
