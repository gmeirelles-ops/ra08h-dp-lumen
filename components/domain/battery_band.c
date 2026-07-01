#include "battery_band.h"

#include <stddef.h>

void battery_band_hysteresis_init(battery_band_hysteresis_t *hysteresis)
{
    if (hysteresis != NULL) {
        hysteresis->band = BATTERY_BAND_NORMAL;
    }
}

static void update_hysteresis_band(battery_band_hysteresis_t *hysteresis,
                                   battery_band_t band)
{
    if (hysteresis != NULL) {
        hysteresis->band = band;
    }
}

static bool is_coupled_absent(uint32_t battery_mv, bool mains_present)
{
    if (!mains_present) {
        return false;
    }

    return battery_mv >= BATTERY_MV_COUPLED_ABSENT_MIN &&
           battery_mv <= BATTERY_MV_COUPLED_ABSENT_HIGH_MAX;
}

static battery_band_t classify_mv(uint32_t battery_mv, bool mains_present,
                                  battery_band_hysteresis_t *hysteresis)
{
    battery_band_t atual = (hysteresis != NULL) ? hysteresis->band : BATTERY_BAND_NORMAL;

    if (battery_mv < BATTERY_MV_ABSENT_MIN || battery_mv > BATTERY_MV_ABSENT_MAX) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_ABSENT);
        return BATTERY_BAND_ABSENT;
    }

    if (is_coupled_absent(battery_mv, mains_present)) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_ABSENT);
        return BATTERY_BAND_ABSENT;
    }

    if (atual == BATTERY_BAND_CRITICAL && battery_mv <= BATTERY_MV_CRITICAL_EXIT) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_CRITICAL);
        return BATTERY_BAND_CRITICAL;
    }

    if (battery_mv <= BATTERY_MV_CRITICAL) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_CRITICAL);
        return BATTERY_BAND_CRITICAL;
    }

    if (atual == BATTERY_BAND_CHARGED && battery_mv >= BATTERY_MV_CHARGED_EXIT) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_CHARGED);
        return BATTERY_BAND_CHARGED;
    }

    if (battery_mv >= BATTERY_MV_CHARGED) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_CHARGED);
        return BATTERY_BAND_CHARGED;
    }

    if (atual == BATTERY_BAND_LOW) {
        if (battery_mv > BATTERY_MV_LOW_EXIT) {
            update_hysteresis_band(hysteresis, BATTERY_BAND_NORMAL);
            return BATTERY_BAND_NORMAL;
        }
        update_hysteresis_band(hysteresis, BATTERY_BAND_LOW);
        return BATTERY_BAND_LOW;
    }

    if (battery_mv <= BATTERY_MV_LOW_ENTRY) {
        update_hysteresis_band(hysteresis, BATTERY_BAND_LOW);
        return BATTERY_BAND_LOW;
    }

    update_hysteresis_band(hysteresis, BATTERY_BAND_NORMAL);
    return BATTERY_BAND_NORMAL;
}

battery_band_t battery_band_classify(uint32_t battery_mv, bool mains_present,
                                     battery_band_hysteresis_t *hysteresis)
{
    return classify_mv(battery_mv, mains_present, hysteresis);
}

battery_band_t battery_band_from_mv(uint32_t battery_mv, battery_band_hysteresis_t *hysteresis)
{
    return classify_mv(battery_mv, false, hysteresis);
}

uint8_t battery_pct_classify(uint32_t battery_mv, bool mains_present)
{
    if (battery_mv < BATTERY_MV_ABSENT_MIN || battery_mv > BATTERY_MV_ABSENT_MAX) {
        return 0;
    }

    if (is_coupled_absent(battery_mv, mains_present)) {
        return 0;
    }

    if (battery_mv <= BATTERY_MV_CRITICAL) {
        return 0;
    }
    if (battery_mv >= BATTERY_MV_CHARGED) {
        return 100;
    }

    uint32_t faixa = BATTERY_MV_CHARGED - BATTERY_MV_CRITICAL;
    uint32_t pct = ((battery_mv - BATTERY_MV_CRITICAL) * 100u) / faixa;
    return (uint8_t)pct;
}

uint8_t battery_pct_from_mv(uint32_t battery_mv)
{
    return battery_pct_classify(battery_mv, false);
}

bool battery_band_led_battery_on(battery_band_t band)
{
    return band == BATTERY_BAND_LOW || band == BATTERY_BAND_CRITICAL;
}
