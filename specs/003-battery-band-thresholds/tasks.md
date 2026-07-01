# Tasks: Battery Band Threshold Recalibration

**Feature**: `003-battery-band-thresholds`

- [x] T001 Update `.specify/memory/constitution.md` critical ≤ 3,8 V
- [x] T002 Update `components/domain/battery_band.h` thresholds + pct comment
- [x] T003 Update `components/domain/telemetry.h` `TELEMETRY_VBAT_ENCODED_BASE_MV=3800`
- [x] T004 Update `components/drivers/board_adc.h` `BOARD_ADC_BATTERY_VALID_MIN_MV=3500`
- [x] T005 Update `tests/unit/test_battery_band.c` for new bands and pct
- [x] T006 Update `tests/unit/test_telemetry_codec.c` for v1.4 values
- [x] T007 Update `tests/unit/test_luminaire_sm.c` critical @ 3800 mV
- [x] T008 Update `tests/unit/test_board_adc_battery_outlier.c` valid min 3500
- [x] T009 Update `scripts/decode-gateway-line.py` LoRa v1.4 decode
- [x] T010 Update `scripts/analyze-soak-log.py` critical/low constants
- [x] T011 Add superseded notes in 001/002 telemetry contracts
- [x] T012 Run host tests + device `make`
- [ ] T013 **hardware-validation** QS-003-01 … QS-003-06 (bench)
