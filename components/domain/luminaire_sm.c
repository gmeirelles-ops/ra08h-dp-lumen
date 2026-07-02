#include "luminaire_sm.h"

#include <stddef.h>

#include "battery_band.h"
#include "board_gpio.h"
#include "button_policy.h"

static battery_band_hysteresis_t s_histerese_bateria;
/* 2 s em faixa crítica before de forçar OFF (evita queda transitória do ADC com carga). */
#define CRITICA_ESTAVEL_TICKS_FORCAR_OFF 40u
/* 1 s com mesma faixa before de mudar LEDs de bateria/carga. */
#define INDICADOR_BATERIA_ESTAVEL_TICKS    20u
/* 5 s após reset: SPOTLIGHT permanece OFF (evita brownout pós-power). */
#define LUMINAIRE_BOOT_GRACE_TICKS         100u

static uint8_t s_ticks_critica_estavel;
static uint16_t s_ticks_grace_boot;
static battery_band_t s_bateria_indicador;
static battery_band_t s_bateria_indicador_candidata;
static uint8_t s_ticks_bateria_indicador;
static bool s_saida_lampada;
static bool s_saida_led_rede;
static bool s_saida_led_bateria;
static bool s_saida_led_carga;

static bool bateria_bloqueia_carga(battery_band_t faixa)
{
    return faixa == BATTERY_BAND_CRITICAL || faixa == BATTERY_BAND_ABSENT;
}

static void aplicar_grace_boot(luminaire_state_t *state)
{
    if (s_ticks_grace_boot > 0) {
        state->load = LOAD_STATE_OFF;
    }
}

bool luminaire_sm_boot_grace_active(void)
{
    return s_ticks_grace_boot > 0;
}

static void sincronizar_bateria_indicador(battery_band_t banda, bool congelar)
{
    if (congelar) {
        return;
    }

    if (banda == s_bateria_indicador_candidata) {
        if (s_ticks_bateria_indicador < INDICADOR_BATERIA_ESTAVEL_TICKS) {
            s_ticks_bateria_indicador++;
        }
    } else {
        s_bateria_indicador_candidata = banda;
        s_ticks_bateria_indicador = 0;
    }

    if (s_ticks_bateria_indicador >= INDICADOR_BATERIA_ESTAVEL_TICKS) {
        s_bateria_indicador = banda;
    }
}

static bool indicador_carga_ligado(operating_mode_t mode, battery_band_t banda)
{
    if (mode == OPERATING_MODE_AC_ACTIVE) {
        return banda != BATTERY_BAND_CHARGED &&
               banda != BATTERY_BAND_ABSENT &&
               banda != BATTERY_BAND_CRITICAL;
    }

    return banda == BATTERY_BAND_CHARGED;
}

static bool indicador_bateria_ligado(operating_mode_t mode, battery_band_t banda)
{
    if (mode == OPERATING_MODE_BATTERY_EMERGENCY) {
        return banda != BATTERY_BAND_ABSENT;
    }

    return battery_band_led_battery_on(banda);
}

static void atualizar_indicadores(luminaire_state_t *state, bool congelar_bateria)
{
    state->led_status = (state->mode == OPERATING_MODE_AC_ACTIVE);
    sincronizar_bateria_indicador(state->battery, congelar_bateria);
    state->led_battery = indicador_bateria_ligado(state->mode, state->battery);
    state->led_load = indicador_carga_ligado(state->mode, s_bateria_indicador);
}

static void entrar_emergencia_bateria(luminaire_state_t *state, bool teste_mantido_na_entrada)
{
    state->mode = OPERATING_MODE_BATTERY_EMERGENCY;

    if (teste_mantido_na_entrada || bateria_bloqueia_carga(state->battery)) {
        state->load = LOAD_STATE_OFF;
    } else {
        state->load = LOAD_STATE_ON;
    }

    atualizar_indicadores(state, false);
}

static void entrar_rede_ativa(luminaire_state_t *state)
{
    state->mode = OPERATING_MODE_AC_ACTIVE;
    state->load = LOAD_STATE_OFF;
    atualizar_indicadores(state, false);
}

static void aplicar_teste_momentaneo(luminaire_state_t *state,
                                     const luminaire_inputs_t *inputs,
                                     diag_button_t *diag_btn)
{
    bool critica = (state->battery == BATTERY_BAND_CRITICAL);
    btn_action_t acao = button_policy_eval(BTN_SOURCE_TEST,
                                               inputs->mains_present,
                                               critica);
    if (inputs->btn_test_held && acao == BTN_ACTION_ACCEPT) {
        if (s_ticks_grace_boot > 0) {
            state->load = LOAD_STATE_OFF;
            return;
        }
        state->load = LOAD_STATE_ON;
        if (diag_btn != NULL) {
            *diag_btn = DIAG_BTN_TEST;
        }
    } else {
        state->load = LOAD_STATE_OFF;
    }
}

static void aplicar_protecao_critica_bateria(luminaire_state_t *state)
{
    if (state->battery == BATTERY_BAND_ABSENT) {
        state->load = LOAD_STATE_OFF;
        s_ticks_critica_estavel = 0;
        return;
    }

    if (state->battery != BATTERY_BAND_CRITICAL) {
        s_ticks_critica_estavel = 0;
        return;
    }

    if (state->load != LOAD_STATE_ON) {
        s_ticks_critica_estavel = 0;
        return;
    }

    if (s_ticks_critica_estavel < CRITICA_ESTAVEL_TICKS_FORCAR_OFF) {
        s_ticks_critica_estavel++;
    }

    if (s_ticks_critica_estavel >= CRITICA_ESTAVEL_TICKS_FORCAR_OFF) {
        state->load = LOAD_STATE_OFF;
    }
}

static void aplicar_toggle_power_bateria(luminaire_state_t *state,
                                         const luminaire_inputs_t *inputs,
                                         diag_button_t *diag_btn)
{
    if (!inputs->btn_power_pressed) {
        return;
    }

    if (s_ticks_grace_boot > 0) {
        if (diag_btn != NULL) {
            *diag_btn = DIAG_BTN_POWER_IGNORED;
        }
        return;
    }

    if (state->load == LOAD_STATE_ON) {
        state->load = LOAD_STATE_OFF;
        s_ticks_critica_estavel = 0;
        if (diag_btn != NULL) {
            *diag_btn = DIAG_BTN_POWER;
        }
        return;
    }

    if (bateria_bloqueia_carga(state->battery)) {
        if (diag_btn != NULL) {
            *diag_btn = DIAG_BTN_POWER_IGNORED;
        }
        return;
    }

    state->load = LOAD_STATE_ON;
    s_ticks_critica_estavel = 0;
    if (diag_btn != NULL) {
        *diag_btn = DIAG_BTN_POWER;
    }
}

void luminaire_sm_init(luminaire_state_t *state, bool mains_present, uint32_t battery_mv)
{
    battery_band_hysteresis_init(&s_histerese_bateria);
    s_ticks_grace_boot = LUMINAIRE_BOOT_GRACE_TICKS;
    s_ticks_critica_estavel = 0;
    s_bateria_indicador = BATTERY_BAND_NORMAL;
    s_bateria_indicador_candidata = BATTERY_BAND_NORMAL;
    s_ticks_bateria_indicador = INDICADOR_BATERIA_ESTAVEL_TICKS;
    s_saida_lampada = false;
    s_saida_led_rede = false;
    s_saida_led_bateria = false;
    s_saida_led_carga = false;

    state->mains = mains_present ? MAINS_STATE_PRESENT : MAINS_STATE_ABSENT;
    state->battery = battery_band_classify(battery_mv, mains_present, &s_histerese_bateria);

    if (mains_present) {
        entrar_rede_ativa(state);
    } else {
        entrar_emergencia_bateria(state, false);
    }

    s_bateria_indicador = state->battery;
    s_bateria_indicador_candidata = state->battery;
    s_ticks_bateria_indicador = INDICADOR_BATERIA_ESTAVEL_TICKS;
    atualizar_indicadores(state, false);
    aplicar_grace_boot(state);
}

void luminaire_sm_update(luminaire_state_t *state, const luminaire_inputs_t *inputs,
                            diag_button_t *diag_btn)
{
    if (state == NULL || inputs == NULL) {
        return;
    }

    if (diag_btn != NULL) {
        *diag_btn = DIAG_BTN_NONE;
    }

    state->mains = inputs->mains_present ? MAINS_STATE_PRESENT : MAINS_STATE_ABSENT;
    state->battery = battery_band_classify(inputs->battery_mv, inputs->mains_present,
                                           &s_histerese_bateria);

    if (state->mode == OPERATING_MODE_AC_ACTIVE && !inputs->mains_present) {
        entrar_emergencia_bateria(state, inputs->btn_test_held);
    } else if (state->mode == OPERATING_MODE_BATTERY_EMERGENCY && inputs->mains_present) {
        entrar_rede_ativa(state);
    }

    if (state->mode == OPERATING_MODE_BATTERY_EMERGENCY) {
        if (inputs->btn_test_held && diag_btn != NULL) {
            *diag_btn = DIAG_BTN_TEST_IGNORED;
        }

        aplicar_toggle_power_bateria(state, inputs, diag_btn);
        aplicar_protecao_critica_bateria(state);
        if (inputs->btn_power_pressed &&
            bateria_bloqueia_carga(state->battery) &&
            state->load == LOAD_STATE_OFF &&
            diag_btn != NULL &&
            *diag_btn == DIAG_BTN_NONE) {
            *diag_btn = DIAG_BTN_POWER_IGNORED;
        }
    } else {
        if (inputs->btn_power_pressed && diag_btn != NULL) {
            *diag_btn = DIAG_BTN_POWER_IGNORED;
        }

        aplicar_teste_momentaneo(state, inputs, diag_btn);

        if (state->battery == BATTERY_BAND_CRITICAL && !inputs->btn_test_held) {
            state->load = LOAD_STATE_OFF;
        }
    }

    bool congelar_indicadores = (state->mode == OPERATING_MODE_AC_ACTIVE) &&
                                inputs->btn_test_held;
    atualizar_indicadores(state, congelar_indicadores);

    if (s_ticks_grace_boot > 0) {
        uint16_t antes = s_ticks_grace_boot;
        s_ticks_grace_boot--;
        aplicar_grace_boot(state);
        if (antes == 1 &&
            state->mode == OPERATING_MODE_BATTERY_EMERGENCY &&
            !bateria_bloqueia_carga(state->battery)) {
            state->load = LOAD_STATE_ON;
        }
    }
}

void luminaire_sm_apply_outputs(const luminaire_state_t *state)
{
    bool lampada;
    bool led_rede;
    bool led_bateria;
    bool led_carga;

    if (state == NULL) {
        return;
    }

    lampada = (state->load == LOAD_STATE_ON);
    led_rede = state->led_status;
    led_bateria = state->led_battery;
    led_carga = state->led_load;

    if (lampada != s_saida_lampada) {
        board_gpio_set_lamp(lampada);
        s_saida_lampada = lampada;
    }
    if (led_rede != s_saida_led_rede) {
        board_gpio_set_led_status(led_rede);
        s_saida_led_rede = led_rede;
    }
    if (led_bateria != s_saida_led_bateria) {
        board_gpio_set_led_battery(led_bateria);
        s_saida_led_bateria = led_bateria;
    }
    if (led_carga != s_saida_led_carga) {
        board_gpio_set_led_load(led_carga);
        s_saida_led_carga = led_carga;
    }
}
