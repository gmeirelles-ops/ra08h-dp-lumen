#include "battery_discharge_monitor.h"

#include <stddef.h>

#define BDM_SLOPE_WINDOW_TICKS (BDM_SLOPE_WINDOW_SEC * BDM_TICKS_PER_SEC)

typedef enum {
    BDM_STATE_IDLE = 0,
    BDM_STATE_DISCHARGING,
} bdm_state_t;

static bdm_state_t s_state;
static uint32_t s_ticks_active;
static uint16_t s_vbat_start_mv;
static uint16_t s_vbat_last_mv;
static uint16_t s_t_to_low_sec;
static bool s_reached_low;
static uint16_t s_slope_window_start_mv;
static uint32_t s_slope_window_ticks;
static int16_t s_slope_mv_per_min;
static battery_discharge_monitor_view_t s_view;

static bool band_blocks_session(battery_band_t band)
{
    return band == BATTERY_BAND_ABSENT || band == BATTERY_BAND_CRITICAL;
}

static void reset_session_metrics(void)
{
    s_ticks_active = 0;
    s_vbat_start_mv = 0;
    s_vbat_last_mv = 0;
    s_t_to_low_sec = BDM_T_TO_LOW_INVALID;
    s_reached_low = false;
    s_slope_window_start_mv = 0;
    s_slope_window_ticks = 0;
    s_slope_mv_per_min = 0;
}

static void update_slope(uint32_t battery_mv)
{
    if (s_slope_window_ticks == 0) {
        s_slope_window_start_mv = (uint16_t)battery_mv;
    }

    s_slope_window_ticks++;
    if (s_slope_window_ticks > BDM_SLOPE_WINDOW_TICKS) {
        uint32_t elapsed_min_x100 =
            (BDM_SLOPE_WINDOW_TICKS * 100u) / (BDM_TICKS_PER_SEC * 60u);
        if (elapsed_min_x100 > 0) {
            int32_t delta = (int32_t)s_slope_window_start_mv - (int32_t)battery_mv;
            s_slope_mv_per_min = (int16_t)((delta * 100) / (int32_t)elapsed_min_x100);
        }
        s_slope_window_ticks = 0;
    }
}

static uint16_t duration_sec_from_ticks(uint32_t ticks)
{
    return (uint16_t)(ticks / BDM_TICKS_PER_SEC);
}

static void populate_view_from_session(const battery_discharge_session_t *session)
{
    s_view.sess_dur = session->duration_sec;
    s_view.t_to_low_sec =
        (session->t_to_low_sec == BDM_T_TO_LOW_INVALID) ? 0 : session->t_to_low_sec;
    s_view.slope_mv_per_min = session->slope_mv_per_min;
    s_view.vbat_start_mv = session->vbat_start_mv;
    s_view.vbat_end_mv = session->vbat_end_mv;
}

static void clear_view_session_fields(void)
{
    s_view.sess_dur = 0;
    s_view.t_to_low_sec = 0;
    s_view.slope_mv_per_min = 0;
    s_view.vbat_start_mv = 0;
    s_view.vbat_end_mv = 0;
}

void battery_discharge_monitor_init(void)
{
    s_state = BDM_STATE_IDLE;
    reset_session_metrics();
    clear_view_session_fields();
    s_view.session_ended = false;
    s_view.last_session.valid = false;
}

static void finish_session(battery_discharge_monitor_view_t *view)
{
    battery_discharge_session_t session = {0};
    uint16_t duration_sec = duration_sec_from_ticks(s_ticks_active);

    session.duration_sec = duration_sec;
    session.vbat_start_mv = s_vbat_start_mv;
    session.vbat_end_mv = s_vbat_last_mv;
    session.slope_mv_per_min = s_slope_mv_per_min;
    session.t_to_low_sec =
        s_reached_low ? s_t_to_low_sec : BDM_T_TO_LOW_INVALID;
    session.valid = (duration_sec >= BDM_SESSION_MIN_SEC) && (s_vbat_start_mv > 0);

    s_view.last_session = session;
    s_view.session_ended = session.valid;

    if (session.valid) {
        populate_view_from_session(&session);
    } else {
        clear_view_session_fields();
    }

    if (view != NULL) {
        *view = s_view;
    }

    s_state = BDM_STATE_IDLE;
    reset_session_metrics();
}

bool battery_discharge_monitor_tick(bool battery_mode,
                                    bool load_on,
                                    bool boot_grace_active,
                                    battery_band_t band,
                                    uint32_t battery_mv,
                                    battery_discharge_monitor_view_t *view)
{
    bool discharging = battery_mode && load_on && !boot_grace_active;

    s_view.session_ended = false;

    if (s_state == BDM_STATE_DISCHARGING) {
        if (!discharging || band_blocks_session(band)) {
            finish_session(view);
            return s_view.session_ended;
        }

        s_ticks_active++;
        s_vbat_last_mv = (uint16_t)battery_mv;
        s_view.sess_dur = duration_sec_from_ticks(s_ticks_active);
        s_view.vbat_start_mv = s_vbat_start_mv;
        s_view.vbat_end_mv = s_vbat_last_mv;
        s_view.slope_mv_per_min = s_slope_mv_per_min;

        if (!s_reached_low &&
            (band == BATTERY_BAND_LOW || band == BATTERY_BAND_CRITICAL)) {
            s_reached_low = true;
            s_t_to_low_sec = duration_sec_from_ticks(s_ticks_active);
            s_view.t_to_low_sec = s_t_to_low_sec;
        }

        update_slope(battery_mv);
        return false;
    }

    if (discharging && !band_blocks_session(band)) {
        s_state = BDM_STATE_DISCHARGING;
        reset_session_metrics();
        s_vbat_start_mv = (uint16_t)battery_mv;
        s_vbat_last_mv = s_vbat_start_mv;
        s_ticks_active = 1;
        s_view.sess_dur = 1;
        s_view.vbat_start_mv = s_vbat_start_mv;
        s_view.vbat_end_mv = s_vbat_last_mv;
        s_view.slope_mv_per_min = 0;
        s_view.t_to_low_sec = 0;
        update_slope(battery_mv);
    }

    return false;
}

const battery_discharge_monitor_view_t *battery_discharge_monitor_current_view(void)
{
    return &s_view;
}
