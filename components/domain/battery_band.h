#ifndef BATTERY_BAND_H
#define BATTERY_BAND_H

#include <stdint.h>

typedef enum {
    BATTERY_BAND_CHARGED,
    BATTERY_BAND_NORMAL,
    BATTERY_BAND_LOW,
    BATTERY_BAND_CRITICAL,
    BATTERY_BAND_ABSENT,
} battery_band_t;

typedef struct {
    battery_band_t band;
} battery_band_hysteresis_t;

#define BATTERY_MV_CHARGED      6700
#define BATTERY_MV_CHARGED_EXIT 6600
#define BATTERY_MV_LOW_ENTRY  5800
#define BATTERY_MV_LOW_EXIT    5900
#define BATTERY_MV_CRITICAL        5400
#define BATTERY_MV_CRITICAL_EXIT  5600
#define BATTERY_MV_ABSENT_MIN    4500
#define BATTERY_MV_ABSENT_MAX    8500

void battery_band_hysteresis_init(battery_band_hysteresis_t *hysteresis);

battery_band_t battery_band_from_mv(uint32_t battery_mv, battery_band_hysteresis_t *hysteresis);

/* Percentual de carga para telemetria (puro).
 * Aproximação linear, limitada a [0,100]:
 *   5,4 V (crítica) -> 0 %, 6,7 V (carregada) -> 100 %.
 * SOC de chumbo-ácido é não linear; aproximação para monitoramento de frota. */
uint8_t battery_pct_from_mv(uint32_t battery_mv);

#endif
