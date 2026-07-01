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
    ASSERT(battery_band_from_mv(5500, &hysteresis) == BATTERY_BAND_NORMAL);

    hysteresis.band = BATTERY_BAND_NORMAL;
    ASSERT(battery_band_from_mv(4000, &hysteresis) == BATTERY_BAND_LOW);
    ASSERT(battery_band_from_mv(3950, &hysteresis) == BATTERY_BAND_LOW);
    ASSERT(battery_band_from_mv(4301, &hysteresis) == BATTERY_BAND_NORMAL);

    hysteresis.band = BATTERY_BAND_NORMAL;
    ASSERT(battery_band_from_mv(3800, &hysteresis) == BATTERY_BAND_CRITICAL);
    ASSERT(battery_band_from_mv(3700, &hysteresis) == BATTERY_BAND_CRITICAL);

    hysteresis.band = BATTERY_BAND_CRITICAL;
    ASSERT(battery_band_from_mv(4050, &hysteresis) == BATTERY_BAND_CRITICAL);
    ASSERT(battery_band_from_mv(4150, &hysteresis) == BATTERY_BAND_NORMAL);

    hysteresis.band = BATTERY_BAND_CHARGED;
    ASSERT(battery_band_from_mv(6650, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_from_mv(6550, &hysteresis) == BATTERY_BAND_NORMAL);

    ASSERT(battery_band_from_mv(3400, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_band_from_mv(8600, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_pct_from_mv(3400) == 0);
    ASSERT(battery_pct_from_mv(8600) == 0);

    ASSERT(battery_band_classify(6000, true, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_band_classify(6500, true, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_band_classify(6699, true, &hysteresis) == BATTERY_BAND_ABSENT);
    ASSERT(battery_band_classify(6700, true, &hysteresis) == BATTERY_BAND_CHARGED);
    ASSERT(battery_band_classify(6000, false, &hysteresis) == BATTERY_BAND_NORMAL);
    ASSERT(battery_pct_classify(6000, true) == 0);
    ASSERT(battery_pct_classify(6000, false) > 0);

    ASSERT(battery_pct_from_mv(3700) == 0);
    ASSERT(battery_pct_from_mv(3800) == 0);
    ASSERT(battery_pct_from_mv(5250) == 50);
    ASSERT(battery_pct_from_mv(6700) == 100);
    ASSERT(battery_pct_from_mv(7000) == 100);

    ASSERT(!battery_band_led_battery_on(BATTERY_BAND_NORMAL));
    ASSERT(!battery_band_led_battery_on(BATTERY_BAND_CHARGED));
    ASSERT(!battery_band_led_battery_on(BATTERY_BAND_ABSENT));
    ASSERT(battery_band_led_battery_on(BATTERY_BAND_LOW));
    ASSERT(battery_band_led_battery_on(BATTERY_BAND_CRITICAL));

    printf("test_battery_band: OK\n");
    return 0;
}
