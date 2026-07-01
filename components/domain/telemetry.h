#ifndef TELEMETRY_H
#define TELEMETRY_H

#include <stdbool.h>
#include <stdint.h>

#include "luminaire_sm.h"

#ifndef TELEMETRY_PRODUCT_ID
#define TELEMETRY_PRODUCT_ID 4
#endif

/* Re-encode trigger when mains_rail byte changes by this many steps (~32 mV). */
#define TELEMETRY_MAINS_RAIL_TRIGGER_DELTA 2u

#define TELEMETRY_MAINS_RAIL_BASE_MV  8000u
#define TELEMETRY_MAINS_RAIL_STEP_MV  16u

#define TELEMETRY_VBAT_ENCODED_BASE_MV  3800u
#define TELEMETRY_VBAT_ENCODED_STEP_MV  8u

typedef struct {
    uint8_t product_id;
    bool mains_present;
    bool load_on;
    bool panic_active;
    bool led_status;
    bool led_battery;
    bool led_load;
    bool mode_battery;
    uint8_t battery_pct;
    uint8_t mains_rail;
    uint8_t vbat_encoded;
    bool discharge_session_end;
} telemetry_snapshot_t;

typedef struct {
    operating_mode_t mode;
    battery_band_t battery;
    load_state_t load;
    mains_state_t mains;
    bool led_status;
    bool led_battery;
    bool led_load;
    uint8_t mains_rail;
} telemetry_trigger_t;

void telemetry_snapshot_build(telemetry_snapshot_t *snapshot,
                              const luminaire_state_t *state,
                              uint32_t battery_mv,
                              uint32_t mains_mv,
                              bool discharge_session_end);

telemetry_trigger_t telemetry_trigger_from_state(const luminaire_state_t *state,
                                                 uint32_t mains_mv);

bool telemetry_trigger_changed(const telemetry_trigger_t *a,
                               const telemetry_trigger_t *b);

#endif
