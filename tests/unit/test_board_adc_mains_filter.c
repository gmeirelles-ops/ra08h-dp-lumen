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

static void sample_mains(board_adc_readings_t *adc, uint32_t mains_mv)
{
    board_adc_stub_set_mains_mv(mains_mv);
    board_adc_force_mains_poll();
    for (int i = 0; i < 3; i++) {
        board_adc_force_mains_poll();
        board_adc_sample(adc);
    }
}

int main(void)
{
    board_adc_readings_t adc;

    platform_tick_init();
    board_adc_init();

    board_adc_stub_set_mains_mv(12000);
    board_adc_boot_warmup(&adc);
    ASSERT(adc.mains_present == true);
    ASSERT(adc.mains_mv >= BOARD_ADC_MAINS_ENTRY_MV);

    board_adc_init();
    board_adc_stub_set_mains_mv(0);
    board_adc_boot_warmup(&adc);
    ASSERT(adc.mains_present == false);

    board_adc_init();

    sample_mains(&adc, 12000);
    ASSERT(adc.mains_present == true);

    sample_mains(&adc, 0);
    ASSERT(adc.mains_present == false);

    sample_mains(&adc, 100);
    ASSERT(adc.mains_present == false);

    sample_mains(&adc, 12000);
    ASSERT(adc.mains_present == true);

    printf("test_board_adc_mains_filter: OK\n");
    return 0;
}
