#include "battery_profile_log.h"

#include "diag_config.h"

#include <stdio.h>
#include <string.h>

#include "battery_band.h"
#include "platform_tick.h"
#include "platform_uart.h"

#ifndef BATTERY_PROFILE_LOG_INTERVAL_MS
#define BATTERY_PROFILE_LOG_INTERVAL_MS 120000u
#endif

typedef enum {
    PROFILE_PHASE_IDLE = 0,
    PROFILE_PHASE_CHARGE,
    PROFILE_PHASE_DISCHARGE,
} profile_phase_t;

static uint32_t s_boot_ms;
static uint32_t s_last_emit_ms;
static uint32_t s_phase_start_ms;
static uint32_t s_phase_start_vbat_mv;
static profile_phase_t s_phase;
static bool s_boot_logged;

static const char *texto_fase(profile_phase_t fase)
{
    switch (fase) {
    case PROFILE_PHASE_CHARGE:
        return "charge";
    case PROFILE_PHASE_DISCHARGE:
        return "discharge";
    default:
        return "idle";
    }
}

static const char *texto_modo(operating_mode_t modo)
{
    switch (modo) {
    case OPERATING_MODE_AC_ACTIVE:
        return "mains";
    case OPERATING_MODE_BATTERY_EMERGENCY:
        return "battery";
    default:
        return "unknown";
    }
}

static const char *texto_faixa(battery_band_t faixa)
{
    switch (faixa) {
    case BATTERY_BAND_CHARGED:
        return "charged";
    case BATTERY_BAND_NORMAL:
        return "normal";
    case BATTERY_BAND_LOW:
        return "low";
    case BATTERY_BAND_CRITICAL:
        return "critical";
    case BATTERY_BAND_ABSENT:
        return "absent";
    default:
        return "unknown";
    }
}

static profile_phase_t detectar_fase(const luminaire_state_t *state)
{
    if (state == NULL) {
        return PROFILE_PHASE_IDLE;
    }

    if (state->mode == OPERATING_MODE_BATTERY_EMERGENCY &&
        state->load == LOAD_STATE_ON) {
        return PROFILE_PHASE_DISCHARGE;
    }

    if (state->mains == MAINS_STATE_PRESENT &&
        state->mode == OPERATING_MODE_AC_ACTIVE) {
        return PROFILE_PHASE_CHARGE;
    }

    return PROFILE_PHASE_IDLE;
}

static void emitir(const char *reason, const luminaire_state_t *state,
                   const board_adc_readings_t *adc,
                   const battery_discharge_monitor_view_t *monitor)
{
    char linha[256];
    char triplo_led[4];
    uint32_t agora = platform_millis();
    uint32_t uptime_sec = (agora - s_boot_ms) / 1000u;
    uint32_t phase_sec = (agora - s_phase_start_ms) / 1000u;
    int32_t vbat_delta = 0;
    uint8_t pct;
    uint16_t sess_dur = 0;
    int16_t slope = 0;
    bool sess_active = false;

    if (state == NULL || adc == NULL) {
        return;
    }

    if (s_phase_start_vbat_mv > 0) {
        vbat_delta = (int32_t)adc->battery_mv - (int32_t)s_phase_start_vbat_mv;
    }

    pct = battery_pct_classify(adc->battery_mv, state->mains == MAINS_STATE_PRESENT);

    triplo_led[0] = state->led_status ? '1' : '0';
    triplo_led[1] = state->led_battery ? '1' : '0';
    triplo_led[2] = state->led_load ? '1' : '0';
    triplo_led[3] = '\0';

    if (monitor != NULL) {
        sess_dur = monitor->sess_dur;
        slope = monitor->slope_mv_per_min;
        sess_active = (s_phase == PROFILE_PHASE_DISCHARGE && sess_dur > 0);
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN PROFILE reason=%s uptime_sec=%lu phase=%s phase_sec=%lu "
             "mode=%s mains=%d batt=%s load=%s led=%s pct=%u "
             "vbat_mv=%u vbat_raw_mv=%u mains_mv=%u vbat_phase_start=%lu "
             "vbat_delta=%ld sess_active=%d sess_dur=%u slope=%d\r\n",
             reason,
             (unsigned long)uptime_sec,
             texto_fase(s_phase),
             (unsigned long)phase_sec,
             texto_modo(state->mode),
             state->mains == MAINS_STATE_PRESENT ? 1 : 0,
             texto_faixa(state->battery),
             state->load == LOAD_STATE_ON ? "on" : "off",
             triplo_led,
             (unsigned)pct,
             (unsigned)adc->battery_mv,
             (unsigned)adc->vbat_j3_mv,
             (unsigned)adc->mains_mv,
             (unsigned long)s_phase_start_vbat_mv,
             (long)vbat_delta,
             sess_active ? 1 : 0,
             (unsigned)sess_dur,
             (int)slope);

    platform_uart_write(linha, strlen(linha));
    s_last_emit_ms = agora;
}

void battery_profile_log_init(void)
{
    s_boot_ms = platform_millis();
    s_last_emit_ms = s_boot_ms;
    s_phase_start_ms = s_boot_ms;
    s_phase_start_vbat_mv = 0;
    s_phase = PROFILE_PHASE_IDLE;
    s_boot_logged = false;
}

void battery_profile_log_tick(const luminaire_state_t *state,
                              const board_adc_readings_t *adc,
                              const battery_discharge_monitor_view_t *monitor)
{
#ifdef DP_LUMEN_PROFILE_LOG
    profile_phase_t nova;
    uint32_t agora;

    if (state == NULL || adc == NULL) {
        return;
    }

    nova = detectar_fase(state);
    if (!s_boot_logged) {
        s_phase = nova;
        s_phase_start_ms = platform_millis();
        s_phase_start_vbat_mv = adc->battery_mv;
        s_boot_logged = true;
        emitir("boot", state, adc, monitor);
        return;
    }

    if (nova != s_phase) {
        s_phase = nova;
        s_phase_start_ms = agora = platform_millis();
        s_phase_start_vbat_mv = adc->battery_mv;
        emitir("phase", state, adc, monitor);
        return;
    }

    agora = platform_millis();
    if ((agora - s_last_emit_ms) >= BATTERY_PROFILE_LOG_INTERVAL_MS) {
        emitir("timer", state, adc, monitor);
    }
#else
    (void)state;
    (void)adc;
    (void)monitor;
#endif
}
