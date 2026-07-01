# Quickstart: Battery Band Thresholds (003)

**Feature**: `003-battery-band-thresholds`  
**Prerequisites**: Firmware with 003 constants flashed; UART J2 @ 115200; optional gateway for QS-003-05.

## QS-003-01 — Normal at 5,5 V (mains)

1. Mains on, battery ~5,5 V (multimeter on J3).
2. Monitor UART 5 min.
3. **Expect**: `batt=normal`, `led` digit 2 (battery) = 0, no `batt=low`.

## QS-003-02 — Low at 4,0 V

1. Discharge or bench supply to **3950 mV** (filtered line `vbat_mv`).
2. **Expect**: `batt=low`, `led.battery` ON (`led` …`1`…).

## QS-003-03 — Critical at 3,8 V

1. VBAT **3750 mV**, battery-emergency mode.
2. **Expect**: `batt=critical`, `load=off`, `btn.power` does not enable load.

## QS-003-04 — Charged

1. Charge to **≥6700 mV** on mains.
2. **Expect**: `batt=charged`, `pct=100`.

## QS-003-05 — Gateway v1.4

1. Battery mode uplink with known VBAT (e.g. 5750 mV).
2. `python3 scripts/decode-gateway-line.py --line '<token>'`
3. **Expect**: `ver=v1.4`, `vbat_mv` ≈ 5744–5752, `pct` ≈ 67.

## QS-003-06 — PROFILE soak

1. `python3 scripts/serial-monitor.py -p /dev/ttyUSB0 --profile-only -o logs/profile-003.txt`
2. Run charge/discharge cycle ≥2 h.
3. `python3 scripts/parse-profile-log.py logs/profile-003.txt -o report.md --csv profile.csv`
4. **Expect**: `phase=charge` segments show rising `vbat_mv`; no `batt=low` until VBAT approaches 4000 mV.

## Host regression

```bash
bash scripts/run-host-tests.sh
cd sdk/ra08h-dp-lumen && make
python3 scripts/decode-gateway-line.py --self-test
```
