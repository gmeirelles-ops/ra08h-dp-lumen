#include "telemetry.h"

#include <stddef.h>

#include "battery_band.h"

void telemetry_snapshot_build(telemetry_snapshot_t *snapshot,
                                   const luminaire_state_t *state,
                                   uint32_t battery_mv)
{
    if (snapshot == NULL || state == NULL) {
        return;
    }

    snapshot->product_id = TELEMETRY_PRODUCT_ID;
    snapshot->mains_present = (state->mains == MAINS_STATE_PRESENT);
    snapshot->load_on = (state->load == LOAD_STATE_ON);
    snapshot->battery_pct = battery_pct_from_mv(battery_mv);
}

telemetry_trigger_t telemetry_trigger_from_state(const luminaire_state_t *state)
{
    telemetry_trigger_t trigger = {0};

    if (state != NULL) {
        trigger.mode = state->mode;
        trigger.battery = state->battery;
        trigger.load = state->load;
        trigger.mains = state->mains;
    }

    return trigger;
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
           a->mains != b->mains;
}
