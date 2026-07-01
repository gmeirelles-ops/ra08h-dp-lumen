#include <stdio.h>
#include <stdlib.h>

#include "battery_discharge_monitor.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void test_session_end(void)
{
    battery_discharge_monitor_view_t view;
    uint32_t tick;

    battery_discharge_monitor_init();

    for (tick = 0; tick < BDM_TICKS_PER_SEC * 12; tick++) {
        ASSERT(!battery_discharge_monitor_tick(true, true, false, BATTERY_BAND_NORMAL,
                                               6600 - (tick / BDM_TICKS_PER_SEC),
                                               &view));
    }

    ASSERT(battery_discharge_monitor_tick(true, false, false, BATTERY_BAND_NORMAL, 6400,
                                          &view));
    ASSERT(view.session_ended);
    ASSERT(view.last_session.valid);
    ASSERT(view.last_session.duration_sec >= BDM_SESSION_MIN_SEC);
    ASSERT(view.last_session.vbat_start_mv > 0);
    ASSERT(view.last_session.vbat_end_mv > 0);
}

static void test_grace_blocks_start(void)
{
    battery_discharge_monitor_view_t view;

    battery_discharge_monitor_init();
    ASSERT(!battery_discharge_monitor_tick(true, true, true, BATTERY_BAND_NORMAL, 6800, &view));
    ASSERT(!battery_discharge_monitor_tick(true, true, true, BATTERY_BAND_NORMAL, 6790, &view));
}

int main(void)
{
    test_session_end();
    test_grace_blocks_start();

    printf("test_battery_discharge_monitor: OK\n");
    return 0;
}
