#include "diag_config.h"
#include "uart_diag.h"

#include <stdio.h>
#include <string.h>

#include "platform_tick.h"
#include "platform_uart.h"

#define DIAG_UART_MAX_LINHAS_POR_SEG 10
#define DIAG_UART_JANELA_MS 1000
#define UART_DIAG_HEARTBEAT_MS 1000

typedef struct {
    operating_mode_t mode;
    mains_state_t mains;
    battery_band_t battery;
    load_state_t load;
    bool led_status;
    bool led_battery;
    bool led_load;
    uint32_t mains_sense_mv;
    uint32_t battery_mv;
    uint32_t window_start_ms;
    uint8_t lines_in_window;
} uart_diag_cache_t;

static uart_diag_cache_t s_cache;
static bool s_cache_valid;
static uint32_t s_ultima_emissao_ms;

static void uart_diag_emit(const luminaire_state_t *state, diag_button_t btn,
                             uint32_t mains_mv, uint32_t battery_mv);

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

static const char *texto_faixa_bateria(battery_band_t faixa)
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

static const char *texto_botao(diag_button_t btn)
{
    switch (btn) {
    case DIAG_BTN_POWER:
        return "power";
    case DIAG_BTN_TEST:
        return "test";
    case DIAG_BTN_POWER_IGNORED:
        return "ignored:power";
    case DIAG_BTN_TEST_IGNORED:
        return "ignored:test";
    default:
        return "none";
    }
}

static bool state_changed(const luminaire_state_t *state, diag_button_t btn,
                         uint32_t mains_mv, uint32_t battery_mv)
{
    if (!s_cache_valid) {
        return true;
    }

    if (btn != DIAG_BTN_NONE) {
        return true;
    }

    (void)mains_mv;
    (void)battery_mv;

    return s_cache.mode != state->mode ||
           s_cache.mains != state->mains ||
           s_cache.battery != state->battery ||
           s_cache.load != state->load ||
           s_cache.led_status != state->led_status ||
           s_cache.led_battery != state->led_battery ||
           s_cache.led_load != state->led_load;
}

static bool limite_taxa_ok(void)
{
    uint32_t agora = platform_millis();

    if (!s_cache_valid || (agora - s_cache.window_start_ms) >= DIAG_UART_JANELA_MS) {
        s_cache.window_start_ms = agora;
        s_cache.lines_in_window = 0;
    }

    if (s_cache.lines_in_window >= DIAG_UART_MAX_LINHAS_POR_SEG) {
        return false;
    }

    s_cache.lines_in_window++;
    return true;
}

void uart_diag_init(void)
{
    memset(&s_cache, 0, sizeof(s_cache));
    s_cache_valid = false;
    s_ultima_emissao_ms = 0;
}

static bool heartbeat_devido(void)
{
    if (!s_cache_valid || s_ultima_emissao_ms == 0) {
        return false;
    }

    return (platform_millis() - s_ultima_emissao_ms) >= UART_DIAG_HEARTBEAT_MS;
}

void uart_diag_poll(const luminaire_state_t *state, diag_button_t btn,
                    uint32_t mains_mv, uint32_t battery_mv)
{
    if (state == NULL) {
        return;
    }

#ifndef DP_LUMEN_UART_DEBUG
    (void)btn;
    (void)mains_mv;
    (void)battery_mv;
    return;
#endif

    if (heartbeat_devido()) {
        s_cache_valid = false;
    }

    uart_diag_emit(state, btn, mains_mv, battery_mv);
}

static void uart_diag_emit(const luminaire_state_t *state, diag_button_t btn,
                             uint32_t mains_mv, uint32_t battery_mv)
{
    char linha[160];
    char triplo_led[4];

    if (state == NULL) {
        return;
    }

    if (!state_changed(state, btn, mains_mv, battery_mv)) {
        return;
    }

    if (!limite_taxa_ok()) {
        return;
    }

    triplo_led[0] = state->led_status ? '1' : '0';
    triplo_led[1] = state->led_battery ? '1' : '0';
    triplo_led[2] = state->led_load ? '1' : '0';
    triplo_led[3] = '\0';

    snprintf(linha, sizeof(linha),
             "DP-LUMEN mode=%s mains=%d batt=%s load=%s led=%s btn=%s mains_mv=%u vbat_mv=%u\r\n",
             texto_modo(state->mode),
             state->mains == MAINS_STATE_PRESENT ? 1 : 0,
             texto_faixa_bateria(state->battery),
             state->load == LOAD_STATE_ON ? "on" : "off",
             triplo_led,
             texto_botao(btn),
             (unsigned)mains_mv,
             (unsigned)battery_mv);

    platform_uart_write(linha, strlen(linha));
    s_ultima_emissao_ms = platform_millis();

    s_cache.mode = state->mode;
    s_cache.mains = state->mains;
    s_cache.battery = state->battery;
    s_cache.load = state->load;
    s_cache.led_status = state->led_status;
    s_cache.led_battery = state->led_battery;
    s_cache.led_load = state->led_load;
    s_cache.mains_sense_mv = mains_mv;
    s_cache.battery_mv = battery_mv;
    s_cache_valid = true;
}
