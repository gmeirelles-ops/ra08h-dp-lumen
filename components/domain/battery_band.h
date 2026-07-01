#ifndef BATTERY_BAND_H
#define BATTERY_BAND_H

#include <stdbool.h>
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
#define BATTERY_MV_LOW_ENTRY    4000
#define BATTERY_MV_LOW_EXIT     4300
#define BATTERY_MV_CRITICAL     3800
#define BATTERY_MV_CRITICAL_EXIT 4100
#define BATTERY_MV_ABSENT_MIN   3500
#define BATTERY_MV_ABSENT_MAX    8500
/* J3 aberto + rede: fantasma típico ~6,0–6,6 V; não sobrepor faixa charged (≥6,7 V). */
#define BATTERY_MV_COUPLED_ABSENT_MIN      6000
#define BATTERY_MV_COUPLED_ABSENT_HIGH_MAX (BATTERY_MV_CHARGED - 1)

void battery_band_hysteresis_init(battery_band_hysteresis_t *hysteresis);

battery_band_t battery_band_classify(uint32_t battery_mv, bool mains_present,
                                     battery_band_hysteresis_t *hysteresis);

/* Sem contexto de rede — apenas faixas por tensão (testes legados). */
battery_band_t battery_band_from_mv(uint32_t battery_mv, battery_band_hysteresis_t *hysteresis);

/* Percentual de carga para telemetria (puro).
 * Aproximação linear, limitada a [0,100]:
 *   3,8 V (crítica) -> 0 %, 6,7 V (carregada) -> 100 %.
 * SOC de chumbo-ácido é não linear; aproximação para monitoramento de frota. */
uint8_t battery_pct_classify(uint32_t battery_mv, bool mains_present);
uint8_t battery_pct_from_mv(uint32_t battery_mv);

/* Indicador físico led.battery (spec 003): ON somente em low ou critical. */
bool battery_band_led_battery_on(battery_band_t band);

#endif
