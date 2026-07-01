#ifndef BATTERY_DISCHARGE_MONITOR_H
#define BATTERY_DISCHARGE_MONITOR_H

#include <stdbool.h>
#include <stdint.h>

#include "battery_band.h"

typedef struct {
    uint16_t duration_sec;
    uint16_t t_to_low_sec;
    int16_t slope_mv_per_min;
    uint16_t vbat_start_mv;
    uint16_t vbat_end_mv;
    bool valid;
} battery_discharge_session_t;

typedef struct {
    uint16_t sess_dur;
    uint16_t t_to_low_sec;
    int16_t slope_mv_per_min;
    uint16_t vbat_start_mv;
    uint16_t vbat_end_mv;
    bool session_ended;
    battery_discharge_session_t last_session;
} battery_discharge_monitor_view_t;

#define BDM_TICKS_PER_SEC           20u
#define BDM_SESSION_MIN_SEC         10u
#define BDM_SLOPE_WINDOW_SEC        300u
#define BDM_T_TO_LOW_INVALID        0xFFFFu

void battery_discharge_monitor_init(void);

bool battery_discharge_monitor_tick(bool battery_mode,
                                    bool load_on,
                                    bool boot_grace_active,
                                    battery_band_t band,
                                    uint32_t battery_mv,
                                    battery_discharge_monitor_view_t *view);

const battery_discharge_monitor_view_t *battery_discharge_monitor_current_view(void);

#endif
