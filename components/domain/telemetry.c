#include "telemetry.h"

#include <stddef.h>

#include "battery_band.h"

static uint8_t encode_mains_rail(uint32_t mains_mv, bool mains_present)
{
    uint32_t encoded;

    if (!mains_present || mains_mv < TELEMETRY_MAINS_RAIL_BASE_MV) {
        return 0;
    }

    encoded = (mains_mv - TELEMETRY_MAINS_RAIL_BASE_MV) / TELEMETRY_MAINS_RAIL_STEP_MV;
    if (encoded > 255u) {
        encoded = 255u;
    }

    return (uint8_t)encoded;
}

void telemetry_snapshot_build(telemetry_snapshot_t *snapshot,
                              const luminaire_state_t *state,
                              uint32_t battery_mv,
                              uint32_t mains_mv,
                              bool discharge_session_end)
{
    if (snapshot == NULL || state == NULL) {
        return;
    }

    snapshot->product_id = TELEMETRY_PRODUCT_ID;
    snapshot->mains_present = (state->mains == MAINS_STATE_PRESENT);
    snapshot->load_on = (state->load == LOAD_STATE_ON);
    snapshot->panic_active = false;
    snapshot->led_status = state->led_status;
    snapshot->led_battery = state->led_battery;
    snapshot->led_load = state->led_load;
    snapshot->mode_battery = (state->mode == OPERATING_MODE_BATTERY_EMERGENCY);
    snapshot->battery_pct = battery_pct_classify(battery_mv, snapshot->mains_present);
    snapshot->mains_rail = encode_mains_rail(mains_mv, snapshot->mains_present);
    if (battery_mv >= TELEMETRY_VBAT_ENCODED_BASE_MV) {
        uint32_t enc = (battery_mv - TELEMETRY_VBAT_ENCODED_BASE_MV) /
                       TELEMETRY_VBAT_ENCODED_STEP_MV;
        if (enc > 255u) {
            enc = 255u;
        }
        snapshot->vbat_encoded = (uint8_t)enc;
    } else {
        snapshot->vbat_encoded = 0;
    }
    snapshot->discharge_session_end = discharge_session_end;
}

telemetry_trigger_t telemetry_trigger_from_state(const luminaire_state_t *state,
                                                 uint32_t mains_mv)
{
    telemetry_trigger_t trigger = {0};

    if (state != NULL) {
        trigger.mode = state->mode;
        trigger.battery = state->battery;
        trigger.load = state->load;
        trigger.mains = state->mains;
        trigger.led_status = state->led_status;
        trigger.led_battery = state->led_battery;
        trigger.led_load = state->led_load;
        trigger.mains_rail = encode_mains_rail(
            mains_mv, state->mains == MAINS_STATE_PRESENT);
    }

    return trigger;
}

static bool mains_rail_trigger_changed(uint8_t a, uint8_t b)
{
    uint8_t delta;

    if (a >= b) {
        delta = a - b;
    } else {
        delta = b - a;
    }

    return delta >= TELEMETRY_MAINS_RAIL_TRIGGER_DELTA;
}

bool telemetry_trigger_changed(const telemetry_trigger_t *a,
                               const telemetry_trigger_t *b)
{
    if (a == NULL || b == NULL) {
        return false;
    }

    return a->mode != b->mode ||
           a->battery != b->battery ||
           a->load != b->load ||
           a->mains != b->mains ||
           a->led_status != b->led_status ||
           a->led_battery != b->led_battery ||
           a->led_load != b->led_load ||
           mains_rail_trigger_changed(a->mains_rail, b->mains_rail);
}
