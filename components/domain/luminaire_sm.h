#ifndef LUMINAIRE_SM_H
#define LUMINAIRE_SM_H

#include <stdbool.h>
#include <stdint.h>

#include "battery_band.h"

typedef enum {
    OPERATING_MODE_AC_ACTIVE,
    OPERATING_MODE_BATTERY_EMERGENCY,
} operating_mode_t;

typedef enum {
    LOAD_STATE_OFF,
    LOAD_STATE_ON,
} load_state_t;

typedef enum {
    MAINS_STATE_ABSENT,
    MAINS_STATE_PRESENT,
} mains_state_t;

typedef struct {
    operating_mode_t mode;
    mains_state_t mains;
    battery_band_t battery;
    load_state_t load;
    bool led_status;
    bool led_battery;
    bool led_load;
} luminaire_state_t;

typedef struct {
    bool mains_present;
    uint32_t battery_mv;
    bool btn_power_pressed;
    bool btn_test_held;
} luminaire_inputs_t;

typedef enum {
    DIAG_BTN_NONE,
    DIAG_BTN_POWER,
    DIAG_BTN_TEST,
    DIAG_BTN_POWER_IGNORED,
    DIAG_BTN_TEST_IGNORED,
} diag_button_t;

void luminaire_sm_init(luminaire_state_t *state, bool mains_present, uint32_t battery_mv);

void luminaire_sm_update(luminaire_state_t *state, const luminaire_inputs_t *inputs,
                            diag_button_t *diag_btn);

void luminaire_sm_apply_outputs(const luminaire_state_t *state);

/* 5 s @ 50 ms tick — proíbe SPOTLIGHT após reset (Phase 17 / FR-012c). */
bool luminaire_sm_boot_grace_active(void);

#endif
