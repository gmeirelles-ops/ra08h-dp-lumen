#!/usr/bin/env bash
# Host unit tests (domain + protocol, no RA-08H hardware).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

if command -v cmake >/dev/null 2>&1; then
  cmake -B build -S . -DDP_LUMEN_BUILD_TESTS=ON
  cmake --build build
  ctest --test-dir build --output-on-failure
  exit 0
fi

INC="-Icomponents/domain -Icomponents/drivers -Icomponents/diag -Icomponents/protocol \
  -Icomponents/connectivity -Icomponents/platform/ra08h"
DEF="-DDP_LUMEN_PLATFORM_STUB -D_POSIX_C_SOURCE=200809L"
SRC_COMMON="components/domain/battery_band.c components/domain/button_policy.c \
  components/domain/luminaire_sm.c components/domain/telemetry.c \
  components/drivers/board_adc.c components/drivers/board_gpio.c components/drivers/debounce.c \
  components/protocol/telemetry_codec.c components/connectivity/lora_radio.c \
  components/platform/ra08h/platform_init.c components/platform/ra08h/platform_tick.c \
  components/platform/ra08h/platform_uart.c components/platform/ra08h/platform_watchdog.c"

for t in test_battery_band test_button_policy test_board_adc_mains_filter \
         test_luminaire_sm test_telemetry_codec; do
  gcc -std=c11 -Wall -Wextra $INC $DEF "tests/unit/${t}.c" $SRC_COMMON -o "/tmp/${t}"
  "/tmp/${t}"
  echo "PASS ${t}"
done
