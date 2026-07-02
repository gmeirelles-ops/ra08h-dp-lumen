#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "battery_band.h"
#include "luminaire_sm.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FALHA %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void tick(luminaire_state_t *state, luminaire_inputs_t inputs, diag_button_t *diag_btn)
{
    luminaire_sm_update(state, &inputs, diag_btn);
}

static void tick_simples(luminaire_state_t *state, luminaire_inputs_t inputs)
{
    diag_button_t btn = DIAG_BTN_NONE;
    tick(state, inputs, &btn);
}

static void esgotar_grace_boot(luminaire_state_t *state, luminaire_inputs_t inputs)
{
    while (luminaire_sm_boot_grace_active()) {
        tick_simples(state, inputs);
    }
}

static void teste_qs03_queda_rede_auto_liga(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7300);

    luminaire_inputs_t inputs = { true, 7300, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.mains_present = false;
    inputs.battery_mv = 6800;
    tick_simples(&state, inputs);

    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.load == LOAD_STATE_ON);
    ASSERT(state.led_status == false);
    ASSERT(state.led_battery == true);
    ASSERT(state.led_load == true);
}

static void teste_qs20_led_rede_apaga_em_bateria(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7000);
    ASSERT(state.led_status == true);

    luminaire_inputs_t inputs = { false, 7000, false, false };
    tick_simples(&state, inputs);

    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.led_status == false);
    ASSERT(state.mains == MAINS_STATE_ABSENT);
}

static void teste_qs04_toggle_power_bateria(void)
{
    luminaire_state_t state;
    diag_button_t btn;

    luminaire_sm_init(&state, false, 6200);
    luminaire_inputs_t inputs = { false, 6200, false, false };
    esgotar_grace_boot(&state, inputs);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.btn_power_pressed = true;
    tick(&state, inputs, &btn);
    ASSERT(btn == DIAG_BTN_POWER);
    ASSERT(state.load == LOAD_STATE_OFF);

    inputs.btn_power_pressed = false;
    tick(&state, inputs, &btn);
    ASSERT(btn == DIAG_BTN_NONE);
    ASSERT(state.load == LOAD_STATE_OFF);

    inputs.btn_power_pressed = true;
    tick(&state, inputs, &btn);
    ASSERT(btn == DIAG_BTN_POWER);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.btn_power_pressed = false;
    tick(&state, inputs, &btn);
    ASSERT(state.load == LOAD_STATE_ON);

    luminaire_sm_init(&state, true, 6200);
    inputs.mains_present = true;
    inputs.btn_power_pressed = true;
    tick(&state, inputs, &btn);
    ASSERT(btn == DIAG_BTN_POWER_IGNORED);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_qs003_led_normal_55v(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 5500);

    luminaire_inputs_t inputs = { true, 5500, false, false };
    tick_simples(&state, inputs);

    ASSERT(state.battery == BATTERY_BAND_NORMAL);
    ASSERT(state.led_battery == false);

    inputs.mains_present = false;
    inputs.battery_mv = 5500;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.battery == BATTERY_BAND_NORMAL);
    ASSERT(state.led_battery == true);
}

static void teste_qs05_led_bateria_baixa(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 3950);

    luminaire_inputs_t inputs = { true, 3950, false, false };
    tick_simples(&state, inputs);
    ASSERT(state.battery == BATTERY_BAND_LOW);
    ASSERT(state.led_battery == true);

    inputs.mains_present = false;
    inputs.battery_mv = 3950;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.led_battery == true);
}

static void teste_qs07_critica_com_rede(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 3750);

    luminaire_inputs_t inputs = { true, 3750, false, false };
    esgotar_grace_boot(&state, inputs);

    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_AC_ACTIVE);
    ASSERT(state.battery == BATTERY_BAND_CRITICAL);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(state.led_battery == true);

    inputs.btn_test_held = true;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.btn_test_held = false;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_qs07_queda_rede_critica(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 3750);

    luminaire_inputs_t inputs = { false, 3750, false, false };
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(state.led_battery == true);
}

static void teste_qs01_rede_ociosa(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7000);

    ASSERT(state.mode == OPERATING_MODE_AC_ACTIVE);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(state.led_status == true);
    ASSERT(state.led_load == false);
}

static void teste_qs01_rede_carregando_verde(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 5900);

    ASSERT(state.mode == OPERATING_MODE_AC_ACTIVE);
    ASSERT(state.battery == BATTERY_BAND_NORMAL);
    ASSERT(state.led_status == true);
    ASSERT(state.led_load == true);
}

static void teste_fantasma_vbat_acoplado_rede(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 6000);

    ASSERT(state.battery == BATTERY_BAND_ABSENT);
    ASSERT(state.led_load == false);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_qs02_teste_momentaneo_rede(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7300);

    luminaire_inputs_t inputs = { true, 7300, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.btn_test_held = true;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.btn_test_held = false;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_qs06_led_carregada_ambos_modos(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7300);

    ASSERT(state.led_load == false);

    luminaire_inputs_t inputs = { true, 7300, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.mains_present = false;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.led_load == true);
}

static void teste_retorno_rede_limpa_carga(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7300);

    luminaire_inputs_t inputs = { true, 7300, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.btn_test_held = true;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.btn_test_held = false;
    inputs.mains_present = false;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.mains_present = true;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_AC_ACTIVE);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_queda_rede_teste_mantido_carga_desligada(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 7300);

    luminaire_inputs_t inputs = { true, 7300, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.btn_test_held = true;
    tick_simples(&state, inputs);
    ASSERT(state.load == LOAD_STATE_ON);

    inputs.mains_present = false;
    tick_simples(&state, inputs);
    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_qs13_rede_bateria_ausente(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 2000);

    ASSERT(state.battery == BATTERY_BAND_ABSENT);
    ASSERT(state.mode == OPERATING_MODE_AC_ACTIVE);
    ASSERT(state.led_load == false);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(state.led_status == true);
}

static void teste_queda_rede_bateria_ausente(void)
{
    luminaire_state_t state;
    luminaire_sm_init(&state, true, 2000);

    luminaire_inputs_t inputs = { false, 2000, false, false };
    tick_simples(&state, inputs);

    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.battery == BATTERY_BAND_ABSENT);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(state.led_battery == false);
    ASSERT(state.led_load == false);
}

static void teste_qs05_teste_ignorado_bateria(void)
{
    luminaire_state_t state;
    diag_button_t btn;

    luminaire_sm_init(&state, false, 6800);
    luminaire_inputs_t inputs = { false, 6800, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.btn_test_held = true;
    tick(&state, inputs, &btn);
    ASSERT(btn == DIAG_BTN_TEST_IGNORED);
    ASSERT(state.load == LOAD_STATE_ON);
}

static void teste_critica_transitoria_mantem_carga(void)
{
    luminaire_state_t state;
    diag_button_t btn = DIAG_BTN_NONE;

    luminaire_sm_init(&state, false, 6200);

    luminaire_inputs_t inputs = { false, 6200, false, false };
    esgotar_grace_boot(&state, inputs);

    inputs.btn_power_pressed = true;
    tick(&state, inputs, &btn);
    inputs.btn_power_pressed = false;
    tick_simples(&state, inputs);

    inputs.btn_power_pressed = true;
    tick(&state, inputs, &btn);
    inputs.btn_power_pressed = false;
    ASSERT(state.load == LOAD_STATE_ON);

    for (int i = 0; i < 10; i++) {
        inputs.battery_mv = 3750;
        tick_simples(&state, inputs);
    }
    ASSERT(state.load == LOAD_STATE_ON);

    for (int i = 0; i < 40; i++) {
        inputs.battery_mv = 3750;
        tick_simples(&state, inputs);
    }
    ASSERT(state.load == LOAD_STATE_OFF);
}

static void teste_boot_bateria_auto_liga(void)
{
    luminaire_state_t state;
    luminaire_inputs_t inputs = {
        .mains_present = false,
        .battery_mv = 6800,
        .btn_power_pressed = false,
        .btn_test_held = false,
    };

    luminaire_sm_init(&state, false, 6800);

    ASSERT(state.mode == OPERATING_MODE_BATTERY_EMERGENCY);
    ASSERT(state.load == LOAD_STATE_OFF);
    ASSERT(luminaire_sm_boot_grace_active());

    for (int i = 0; i < 99; i++) {
        luminaire_sm_update(&state, &inputs, NULL);
        ASSERT(state.load == LOAD_STATE_OFF);
    }

    luminaire_sm_update(&state, &inputs, NULL);
    ASSERT(!luminaire_sm_boot_grace_active());
    ASSERT(state.load == LOAD_STATE_ON);
    ASSERT(state.led_status == false);
    ASSERT(state.led_battery == true);
}

int main(void)
{
    teste_qs01_rede_ociosa();
    teste_qs01_rede_carregando_verde();
    teste_qs02_teste_momentaneo_rede();
    teste_qs03_queda_rede_auto_liga();
    teste_qs20_led_rede_apaga_em_bateria();
    teste_qs04_toggle_power_bateria();
    teste_qs05_teste_ignorado_bateria();
    teste_qs003_led_normal_55v();
    teste_qs05_led_bateria_baixa();
    teste_qs06_led_carregada_ambos_modos();
    teste_retorno_rede_limpa_carga();
    teste_queda_rede_teste_mantido_carga_desligada();
    teste_qs07_critica_com_rede();
    teste_qs07_queda_rede_critica();
    teste_qs13_rede_bateria_ausente();
    teste_fantasma_vbat_acoplado_rede();
    teste_queda_rede_bateria_ausente();
    teste_critica_transitoria_mantem_carga();
    teste_boot_bateria_auto_liga();

    printf("test_luminaire_sm: OK\n");
    return 0;
}
