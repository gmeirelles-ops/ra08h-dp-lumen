#include "diag_trace.h"

#ifndef DP_LUMEN_TRACE

void diag_trace_init(void)
{
}

void diag_trace_boot_adc(const board_adc_readings_t *adc, bool raw_pwr, bool raw_tst)
{
    (void)adc;
    (void)raw_pwr;
    (void)raw_tst;
}

void diag_trace_adc(const board_adc_readings_t *adc, bool rede_poll_novo)
{
    (void)adc;
    (void)rede_poll_novo;
}

void diag_trace_mains_edge(bool rede_anterior, bool rede_atual)
{
    (void)rede_anterior;
    (void)rede_atual;
}

void diag_trace_buttons(bool raw_pwr, bool raw_tst, bool edge_pwr, bool held_tst)
{
    (void)raw_pwr;
    (void)raw_tst;
    (void)edge_pwr;
    (void)held_tst;
}

void diag_trace_state(const luminaire_state_t *before, const luminaire_state_t *after,
                      diag_button_t diag_btn)
{
    (void)before;
    (void)after;
    (void)diag_btn;
}

void diag_trace_outputs(bool lamp, bool led_rede, bool led_bateria, bool led_carga)
{
    (void)lamp;
    (void)led_rede;
    (void)led_bateria;
    (void)led_carga;
}

void diag_trace_heartbeat(uint32_t tick, const board_adc_readings_t *adc,
                          bool raw_pwr, bool raw_tst, const luminaire_state_t *state)
{
    (void)tick;
    (void)adc;
    (void)raw_pwr;
    (void)raw_tst;
    (void)state;
}

#else

#include <stdio.h>
#include <string.h>

#include "board_pins.h"
#include "platform_init.h"
#include "platform_tick.h"
#include "platform_uart.h"

#define RASTREIO_HEARTBEAT_MS 2000
#define RASTREIO_BAT_DELTA_MV  100u
#define RASTREIO_TRILHO_DELTA_MV 100u

static uint32_t s_ultimo_heartbeat_ms;
static bool s_cache_adc_valido;
static bool s_cache_mains_present;
static uint32_t s_cache_trilho_mv;
static uint32_t s_cache_battery_mv;
static bool s_cache_raw_pwr;
static bool s_cache_raw_tst;
static bool s_cache_edge_pwr;
static bool s_cache_held_tst;
static bool s_cache_lamp;
static bool s_cache_led_rede;
static bool s_cache_led_bateria;
static bool s_cache_led_carga;
static bool s_cache_saidas_valido;

static void rastreio_emitir(const char *linha)
{
    if (linha != NULL) {
        platform_uart_write(linha, strlen(linha));
    }
}

static const char *texto_modo(operating_mode_t modo)
{
    return (modo == OPERATING_MODE_AC_ACTIVE) ? "mains" : "battery";
}

static const char *texto_carga(load_state_t carga)
{
    return (carga == LOAD_STATE_ON) ? "on" : "off";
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
        return "?";
    }
}

static const char *texto_diag_btn(diag_button_t btn)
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

void diag_trace_init(void)
{
    s_ultimo_heartbeat_ms = 0;
    s_cache_adc_valido = false;
    s_cache_saidas_valido = false;
}

void diag_trace_boot_adc(const board_adc_readings_t *adc, bool raw_pwr, bool raw_tst)
{
    char linha[256];

    if (adc == NULL) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE boot mains_present=%d mains_mv=%u vbat_mv=%u "
             "raw_btn_power=%d raw_btn_test=%d pin_pwr_alto=%d pin_tst_alto=%d "
             "(pressed=1 if active-low)\r\n",
             adc->mains_present ? 1 : 0,
             (unsigned)adc->mains_mv,
             (unsigned)adc->battery_mv,
             raw_pwr ? 1 : 0,
             raw_tst ? 1 : 0,
             platform_gpio_is_high(BOARD_GPIO_BTN_POWER) ? 1 : 0,
             platform_gpio_is_high(BOARD_GPIO_BTN_TEST) ? 1 : 0);
    rastreio_emitir(linha);

    s_cache_mains_present = adc->mains_present;
    s_cache_trilho_mv = adc->mains_mv;
    s_cache_battery_mv = adc->battery_mv;
    s_cache_raw_pwr = raw_pwr;
    s_cache_raw_tst = raw_tst;
    s_cache_adc_valido = true;
}

void diag_trace_adc(const board_adc_readings_t *adc, bool rede_poll_novo)
{
    char linha[256];
    bool mudou = false;

    if (adc == NULL) {
        return;
    }

    if (!s_cache_adc_valido) {
        mudou = true;
    } else if (adc->mains_present != s_cache_mains_present) {
        mudou = true;
    } else if (rede_poll_novo &&
               ((adc->mains_mv > s_cache_trilho_mv + RASTREIO_TRILHO_DELTA_MV) ||
                (adc->mains_mv + RASTREIO_TRILHO_DELTA_MV < s_cache_trilho_mv))) {
        mudou = true;
    } else if ((adc->battery_mv > s_cache_battery_mv + RASTREIO_BAT_DELTA_MV) ||
               (adc->battery_mv + RASTREIO_BAT_DELTA_MV < s_cache_battery_mv)) {
        mudou = true;
    }

    if (!mudou) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE adc mains_present=%d mains_mv=%u vbat_mv=%u mains_poll=%d\r\n",
             adc->mains_present ? 1 : 0,
             (unsigned)adc->mains_mv,
             (unsigned)adc->battery_mv,
             rede_poll_novo ? 1 : 0);
    rastreio_emitir(linha);

    s_cache_mains_present = adc->mains_present;
    s_cache_trilho_mv = adc->mains_mv;
    s_cache_battery_mv = adc->battery_mv;
    s_cache_adc_valido = true;
}

void diag_trace_mains_edge(bool rede_anterior, bool rede_atual)
{
    char linha[96];

    if (rede_anterior == rede_atual) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE mains_edge %d->%d\r\n",
             rede_anterior ? 1 : 0,
             rede_atual ? 1 : 0);
    rastreio_emitir(linha);
}

void diag_trace_buttons(bool raw_pwr, bool raw_tst, bool edge_pwr, bool held_tst)
{
    char linha[128];
    bool mudou = (raw_pwr != s_cache_raw_pwr) ||
                 (raw_tst != s_cache_raw_tst) ||
                 edge_pwr ||
                 (held_tst != s_cache_held_tst);

    if (!mudou && !edge_pwr) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE btn raw_power=%d raw_test=%d edge_power=%d held_test=%d "
             "pin_pwr_alto=%d pin_tst_alto=%d\r\n",
             raw_pwr ? 1 : 0,
             raw_tst ? 1 : 0,
             edge_pwr ? 1 : 0,
             held_tst ? 1 : 0,
             platform_gpio_is_high(BOARD_GPIO_BTN_POWER) ? 1 : 0,
             platform_gpio_is_high(BOARD_GPIO_BTN_TEST) ? 1 : 0);
    rastreio_emitir(linha);

    s_cache_raw_pwr = raw_pwr;
    s_cache_raw_tst = raw_tst;
    s_cache_edge_pwr = edge_pwr;
    s_cache_held_tst = held_tst;
}

void diag_trace_state(const luminaire_state_t *before, const luminaire_state_t *after,
                      diag_button_t diag_btn)
{
    char linha[256];
    bool mudou = false;

    if (before == NULL || after == NULL) {
        return;
    }

    mudou = (before->mode != after->mode) ||
            (before->load != after->load) ||
            (before->mains != after->mains) ||
            (before->battery != after->battery) ||
            (diag_btn != DIAG_BTN_NONE);

    if (!mudou) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE sm mode=%s->%s mains=%d->%d batt=%s->%s load=%s->%s btn=%s\r\n",
             texto_modo(before->mode),
             texto_modo(after->mode),
             before->mains == MAINS_STATE_PRESENT ? 1 : 0,
             after->mains == MAINS_STATE_PRESENT ? 1 : 0,
             texto_faixa(before->battery),
             texto_faixa(after->battery),
             texto_carga(before->load),
             texto_carga(after->load),
             texto_diag_btn(diag_btn));
    rastreio_emitir(linha);
}

void diag_trace_outputs(bool lamp, bool led_rede, bool led_bateria, bool led_carga)
{
    char linha[120];

    if (s_cache_saidas_valido &&
        lamp == s_cache_lamp &&
        led_rede == s_cache_led_rede &&
        led_bateria == s_cache_led_bateria &&
        led_carga == s_cache_led_carga) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE gpio lamp=%d led_status=%d led_battery=%d led_load=%d\r\n",
             lamp ? 1 : 0,
             led_rede ? 1 : 0,
             led_bateria ? 1 : 0,
             led_carga ? 1 : 0);
    rastreio_emitir(linha);

    s_cache_lamp = lamp;
    s_cache_led_rede = led_rede;
    s_cache_led_bateria = led_bateria;
    s_cache_led_carga = led_carga;
    s_cache_saidas_valido = true;
}

void diag_trace_heartbeat(uint32_t tick, const board_adc_readings_t *adc,
                          bool raw_pwr, bool raw_tst, const luminaire_state_t *state)
{
    char linha[256];
    uint32_t agora = platform_millis();

    if (adc == NULL || state == NULL) {
        return;
    }

    if (s_ultimo_heartbeat_ms != 0 &&
        (agora - s_ultimo_heartbeat_ms) < RASTREIO_HEARTBEAT_MS) {
        return;
    }

    snprintf(linha, sizeof(linha),
             "DP-LUMEN TRACE alive tick=%lu mains=%d mains_mv=%u vbat_mv=%u "
             "raw_pwr=%d raw_tst=%d mode=%s load=%s band=%s\r\n",
             (unsigned long)tick,
             adc->mains_present ? 1 : 0,
             (unsigned)adc->mains_mv,
             (unsigned)adc->battery_mv,
             raw_pwr ? 1 : 0,
             raw_tst ? 1 : 0,
             texto_modo(state->mode),
             texto_carga(state->load),
             texto_faixa(state->battery));
    rastreio_emitir(linha);
    s_ultimo_heartbeat_ms = agora;
}

#endif
