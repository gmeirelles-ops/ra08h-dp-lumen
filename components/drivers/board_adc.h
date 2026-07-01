#ifndef BOARD_ADC_H
#define BOARD_ADC_H

#include <stdbool.h>
#include <stdint.h>

#define BOARD_ADC_VREF_MV           3300
#define BOARD_ADC_DIVIDER_RATIO 11
#define BOARD_ADC_SAMPLES          8

#define BOARD_ADC_MAINS_ENTRY_MV   10000
#define BOARD_ADC_MAINS_EXIT_MV     9000
#define BOARD_ADC_MAINS_POLL_MS      1000
#define BOARD_ADC_MAINS_STABLE_MS   1000
#define BOARD_ADC_TICK_MS           50
#define BOARD_ADC_MIN_VALID_MV     500
#define BOARD_ADC_BATTERY_VALID_MIN_MV 3500
#define BOARD_ADC_BATTERY_VALID_MAX_MV 9000

bool board_adc_battery_mv_valid(uint32_t battery_mv);

typedef struct {
    uint32_t battery_mv;
    uint32_t mains_sense_mv;
    uint32_t vbat_j3_mv;
    uint32_t mains_mv;
    bool mains_present;
} board_adc_readings_t;

void board_adc_init(void);

/* Poll mains filter until stable (boot only). Avoids false battery mode when AC is on. */
void board_adc_boot_warmup(board_adc_readings_t *out);

void board_adc_sample(board_adc_readings_t *out);

bool board_adc_last_sample_updated_mains(void);

void board_adc_force_mains_poll(void);

uint32_t board_adc_read_battery_mv(void);

uint32_t board_adc_read_mains_mv(void);

bool board_adc_mains_present(void);

#ifdef DP_LUMEN_PLATFORM_STUB
void board_adc_stub_set_battery_mv(uint32_t mv);
void board_adc_stub_set_mains_mv(uint32_t mv);
#endif

#endif
