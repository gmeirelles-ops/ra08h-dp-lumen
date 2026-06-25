#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stdbool.h>
#include <stdint.h>

#include "luminaire_sm.h"

/* ID provisório do tipo de produto (FR-017). Não final. */
#ifndef TELEMETRY_PRODUCT_ID
#define TELEMETRY_PRODUCT_ID 4
#endif

typedef struct {
    uint8_t product_id;
    bool mains_present;
    bool load_on;
    uint8_t battery_pct;
} telemetry_snapshot_t;

typedef struct {
    operating_mode_t mode;
    battery_band_t battery;
    load_state_t load;
    mains_state_t mains;
} telemetry_trigger_t;

void telemetry_snapshot_build(telemetry_snapshot_t *snapshot,
                                   const luminaire_state_t *state,
                                   uint32_t battery_mv);

telemetry_trigger_t telemetry_trigger_from_state(const luminaire_state_t *state);

bool telemetry_trigger_changed(const telemetry_trigger_t *a,
                              const telemetry_trigger_t *b);

#endif
