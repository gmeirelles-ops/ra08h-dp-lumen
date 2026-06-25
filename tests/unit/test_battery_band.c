#include <stdio.h>
#include <stdlib.h>

#include "battery_band.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FALHA %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

int main(void)
{
    battery_band_hysteresis_t hysteresis;
    battery_band_hysteresis_init(&hysteresis);

    ASSERT(battery_band_from_mv(7000, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_from_mv(6700, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_from_mv(6500, &hysteresis) == BATTERY_BAND_NORMAL);
    ASSERT(battery_band_from_mv(5900, &hysteresis) == BATTERY_BAND_NORMAL);

    hysteresis.band = BATTERY_BAND_NORMAL;
    ASSERT(battery_band_from_mv(5800, &hysteresis) == BATTERY_BAND_LOW);
    ASSERT(battery_band_from_mv(5850, &hysteresis) == BATTERY_BAND_LOW);
    ASSERT(battery_band_from_mv(5890, &hysteresis) == BATTERY_BAND_LOW);
    ASSERT(battery_band_from_mv(5901, &hysteresis) == BATTERY_BAND_NORMAL);

    ASSERT(battery_band_from_mv(5400, &hysteresis) == BATTERY_BAND_CRITICAL);
    ASSERT(battery_band_from_mv(5000, &hysteresis) == BATTERY_BAND_CRITICAL);
    ASSERT(battery_band_from_mv(5500, &hysteresis) == BATTERY_BAND_CRITICAL);
    ASSERT(battery_band_from_mv(5650, &hysteresis) == BATTERY_BAND_LOW);

    hysteresis.band = BATTERY_BAND_CHARGED;
    ASSERT(battery_band_from_mv(6650, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_from_mv(6550, &hysteresis) == BATTERY_BAND_NORMAL);

    ASSERT(battery_band_from_mv(4000, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_band_from_mv(7400, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_from_mv(8600, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_pct_from_mv(4000) == 0);
    ASSERT(battery_pct_from_mv(8600) == 0);

    ASSERT(battery_pct_from_mv(5000) == 0);
    ASSERT(battery_pct_from_mv(5400) == 0);
    ASSERT(battery_pct_from_mv(6050) == 50);
    ASSERT(battery_pct_from_mv(6700) == 100);
    ASSERT(battery_pct_from_mv(7000) == 100);

    printf("test_battery_band: OK\n");
    return 0;
}
