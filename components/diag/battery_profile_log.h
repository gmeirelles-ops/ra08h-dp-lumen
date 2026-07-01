#ifndef BATTERY_PROFILE_LOG_H
#define BATTERY_PROFILE_LOG_H

#include "battery_discharge_monitor.h"
#include "board_adc.h"
#include "luminaire_sm.h"

void battery_profile_log_init(void);

void battery_profile_log_tick(const luminaire_state_t *state,
                              const board_adc_readings_t *adc,
                              const battery_discharge_monitor_view_t *monitor);

#endif
