#include <stdio.h>
#include <stdlib.h>

#include "board_adc.h"
#include "platform_tick.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void sample_battery(board_adc_readings_t *adc, uint32_t battery_mv)
{
    board_adc_stub_set_battery_mv(battery_mv);
    board_adc_sample(adc);
}

int main(void)
{
    board_adc_readings_t adc;

    platform_tick_init();
    board_adc_init();

    ASSERT(!board_adc_battery_mv_valid(3400));
    ASSERT(board_adc_battery_mv_valid(3500));
    ASSERT(!board_adc_battery_mv_valid(9500));
    ASSERT(board_adc_battery_mv_valid(6800));

    sample_battery(&adc, 6800);
    uint32_t baseline = adc.battery_mv;
    ASSERT(board_adc_battery_mv_valid(baseline));

    sample_battery(&adc, 2500000);
    ASSERT(adc.battery_mv == baseline);
    ASSERT(adc.vbat_j3_mv > BOARD_ADC_BATTERY_VALID_MAX_MV);

    board_adc_init();
    sample_battery(&adc, 2500000);
    ASSERT(adc.battery_mv == 0);

    sample_battery(&adc, 6600);
    baseline = adc.battery_mv;
    ASSERT(board_adc_battery_mv_valid(baseline));

    for (int i = 0; i < 5; i++) {
        sample_battery(&adc, 2500000);
        ASSERT(adc.battery_mv == baseline);
    }

    printf("test_board_adc_battery_outlier: OK\n");
    return 0;
}
