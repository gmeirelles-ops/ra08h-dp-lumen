#include "board_adc.h"
#include "board_gpio.h"
#include "debounce.h"
#include "lora_radio.h"
#include "luminaire_sm.h"
#include "platform_init.h"
#include "platform_tick.h"
#include "platform_uart.h"
#include "telemetry.h"
#include "telemetry_codec.h"
#include "uart_diag.h"
#include "loop_diag.h"
#include "diag_trace.h"

#include <stdint.h>

/* Heartbeat de 15 min no tick de 50 ms (FR-019). */
#define TELEMETRY_TICKS_HEARTBEAT (15u * 60u * 1000u / 50u)
/* Suprime TX LoRa brevemente após queda de rede (FR-042). */
#define TELEMETRY_TICKS_SUPPRESS           40u
/* Após boot: aguardar before do 1º TX LoRa (evita brownout no tick 1). */
#define TELEMETRY_TICKS_SUPPRESS_BOOT      200u
/* Reagenda TX quando condições de energia não permitem (FR-042). */
#define TELEMETRY_TICKS_RESCHEDULE_LORA     1200u
/* Aguarda após apagar lâmpada before de TX LoRa (pico de consumo). */
#define TELEMETRY_TICKS_AFTER_LOAD_OFF     200u
/* Tensão mínima em J3 para TX LoRa sem risco de brownout em bancada. */
#define TELEMETRY_BATTERY_MIN_TX_MV        5900u
/* Faixa de bateria estável before de contar como mudança (ADC ruidoso). */
#define TELEMETRY_BAND_STABLE_TICKS      20u

static luminaire_state_t s_state;
static debounce_t s_deb_power;
static debounce_t s_deb_test;

static telemetry_trigger_t s_last_trigger;
static uint32_t s_ticks_desde_tx;
static bool s_mains_present_prev;
static uint32_t s_ticks_suppress_telemetry;
static uint32_t s_tick_loop;
static uint32_t s_ticks_since_load_off;
static bool s_load_on_prev;
static battery_band_t s_telemetry_band_candidate;
static uint32_t s_band_stable_count;

static bool telemetry_lora_budget_ok(const luminaire_state_t *state, uint32_t battery_mv)
{
    if (state == NULL) {
        return false;
    }
    if (state->load == LOAD_STATE_ON) {
        return false;
    }
    if (s_ticks_since_load_off < TELEMETRY_TICKS_AFTER_LOAD_OFF) {
        return false;
    }
    if (battery_mv < TELEMETRY_BATTERY_MIN_TX_MV) {
        return false;
    }
    return true;
}

static void telemetry_reschedule_lora(void)
{
    if (s_ticks_suppress_telemetry < TELEMETRY_TICKS_RESCHEDULE_LORA) {
        s_ticks_suppress_telemetry = TELEMETRY_TICKS_RESCHEDULE_LORA;
    }
}

static telemetry_trigger_t telemetry_trigger_effective(const luminaire_state_t *state)
{
    telemetry_trigger_t trigger = telemetry_trigger_from_state(state);

    if (s_band_stable_count < TELEMETRY_BAND_STABLE_TICKS) {
        trigger.battery = s_last_trigger.battery;
    }

    return trigger;
}

static void telemetry_update_band_stability(const luminaire_state_t *state)
{
    if (state == NULL) {
        return;
    }

    if (state->battery == s_telemetry_band_candidate) {
        if (s_band_stable_count < TELEMETRY_BAND_STABLE_TICKS) {
            s_band_stable_count++;
        }
    } else {
        s_telemetry_band_candidate = state->battery;
        s_band_stable_count = 0;
    }
}

static void telemetry_update_load_window(const luminaire_state_t *state)
{
    bool carga_ligada = (state != NULL) && (state->load == LOAD_STATE_ON);

    if (s_load_on_prev && !carga_ligada) {
        s_ticks_since_load_off = 0;
    }
    if (!carga_ligada && s_ticks_since_load_off < UINT32_MAX) {
        s_ticks_since_load_off++;
    }
    s_load_on_prev = carga_ligada;
}

static void telemetry_service(const luminaire_state_t *state, uint32_t battery_mv)
{
    if (lora_radio_busy() || state == NULL) {
        return;
    }

    telemetry_trigger_t atual = telemetry_trigger_effective(state);
    bool mudou = telemetry_trigger_changed(&atual, &s_last_trigger);

    if (!mudou && s_ticks_desde_tx < TELEMETRY_TICKS_HEARTBEAT) {
        return;
    }

    if (!telemetry_lora_budget_ok(state, battery_mv)) {
        telemetry_reschedule_lora();
        return;
    }

    telemetry_snapshot_t snapshot;
    telemetry_snapshot_build(&snapshot, state, battery_mv);

    uint8_t frame[TELEMETRY_FRAME_SIZE];
    size_t tamanho = telemetry_encode(&snapshot, frame, sizeof(frame));

    if (tamanho > 0 && lora_radio_send(frame, tamanho)) {
        s_last_trigger = atual;
        s_ticks_desde_tx = 0;
    }
}

int main(void)
{
    board_adc_readings_t adc;
    bool raw_pwr;
    bool raw_tst;

    platform_init();
    platform_tick_init();
    platform_boot_log("platform_tick");

    board_gpio_init();
    platform_boot_log("board_gpio");

    board_adc_init();
    platform_boot_log("board_adc");

    uart_diag_init();
    diag_trace_init();
    platform_boot_log("uart_diag");

    loop_diag_init();
    platform_boot_log("loop_diag");

    lora_radio_init();
    platform_boot_log("lora_radio");

    debounce_init(&s_deb_power);
    debounce_set_ticks(&s_deb_power, DEBOUNCE_TICKS_POWER);
    platform_boot_log("debounce_power");

    debounce_init(&s_deb_test);
    platform_boot_log("debounce_test");

    for (int i = 0; i < 5; i++) {
        board_adc_sample(&adc);
        platform_tick_wait();
    }
    platform_boot_log("adc_stabilization");

    raw_pwr = board_gpio_read_btn_power();
    raw_tst = board_gpio_read_btn_test();
    diag_trace_boot_adc(&adc, raw_pwr, raw_tst);

    luminaire_sm_init(&s_state, adc.mains_present, adc.battery_mv);
    platform_boot_log("luminaire_sm");

    luminaire_sm_apply_outputs(&s_state);
    diag_trace_outputs(s_state.load == LOAD_STATE_ON,
                         s_state.led_status,
                         s_state.led_battery,
                         s_state.led_load);
    platform_boot_log("luminaire_sm_outputs");

    uart_diag_poll(&s_state, DIAG_BTN_NONE, adc.mains_sense_mv, adc.battery_mv);
    platform_boot_log("boot_complete");

    s_last_trigger = telemetry_trigger_from_state(&s_state);
    s_ticks_desde_tx = 0;
    s_mains_present_prev = adc.mains_present;
    s_ticks_suppress_telemetry = TELEMETRY_TICKS_SUPPRESS_BOOT;
    s_tick_loop = 0;
    s_ticks_since_load_off = TELEMETRY_TICKS_AFTER_LOAD_OFF;
    s_load_on_prev = (s_state.load == LOAD_STATE_ON);
    s_telemetry_band_candidate = s_state.battery;
    s_band_stable_count = TELEMETRY_BAND_STABLE_TICKS;
    platform_boot_log("loop_started");

    while (1) {
        loop_diag_mark(LOOP_STAGE_WAIT);
        platform_tick_wait();

        loop_diag_mark(LOOP_STAGE_ADC);
        board_adc_sample(&adc);
        diag_trace_adc(&adc, board_adc_last_sample_updated_mains());

        loop_diag_mark(LOOP_STAGE_MAINS_EDGE);
        if (s_mains_present_prev && !adc.mains_present) {
            s_ticks_suppress_telemetry = TELEMETRY_TICKS_SUPPRESS;
            board_adc_force_mains_poll();
        }
        diag_trace_mains_edge(s_mains_present_prev, adc.mains_present);
        s_mains_present_prev = adc.mains_present;

        loop_diag_mark(LOOP_STAGE_DEBOUNCE);
        raw_pwr = board_gpio_read_btn_power();
        raw_tst = board_gpio_read_btn_test();
        bool botao_power_pressionado = debounce_tick(&s_deb_power, raw_pwr);
        (void)debounce_tick(&s_deb_test, raw_tst);
        bool botao_teste_mantido = debounce_is_pressed(&s_deb_test);
        diag_trace_buttons(raw_pwr, raw_tst, botao_power_pressionado, botao_teste_mantido);

        luminaire_inputs_t inputs = {
            .mains_present = adc.mains_present,
            .battery_mv = adc.battery_mv,
            .btn_power_pressed = botao_power_pressionado,
            .btn_test_held = botao_teste_mantido,
        };

        loop_diag_mark(LOOP_STAGE_SM);
        luminaire_state_t state_before = s_state;
        diag_button_t diag_btn = DIAG_BTN_NONE;
        luminaire_sm_update(&s_state, &inputs, &diag_btn);
        diag_trace_state(&state_before, &s_state, diag_btn);

        loop_diag_mark(LOOP_STAGE_GPIO);
        luminaire_sm_apply_outputs(&s_state);
        diag_trace_outputs(s_state.load == LOAD_STATE_ON,
                             s_state.led_status,
                             s_state.led_battery,
                             s_state.led_load);

        telemetry_update_band_stability(&s_state);
        telemetry_update_load_window(&s_state);

        loop_diag_mark(LOOP_STAGE_UART);
        uart_diag_poll(&s_state, diag_btn, adc.mains_sense_mv, adc.battery_mv);

        if (s_ticks_desde_tx < TELEMETRY_TICKS_HEARTBEAT) {
            s_ticks_desde_tx++;
        }

        loop_diag_mark(LOOP_STAGE_LORA_PRE);
        lora_radio_process();
        loop_diag_mark(LOOP_STAGE_LORA_POST);

        if (s_ticks_suppress_telemetry > 0) {
            s_ticks_suppress_telemetry--;
        } else {
            loop_diag_mark(LOOP_STAGE_TELEM_PRE);
            telemetry_service(&s_state, adc.vbat_j3_mv);
            loop_diag_mark(LOOP_STAGE_TELEM_POST);
        }

        loop_diag_mark(LOOP_STAGE_END);
        loop_diag_tick_done();
        s_tick_loop++;
        diag_trace_heartbeat(s_tick_loop, &adc, raw_pwr, raw_tst, &s_state);
        loop_diag_heartbeat(adc.mains_present, adc.mains_mv, adc.vbat_j3_mv,
                            lora_radio_busy(), s_ticks_suppress_telemetry,
                            botao_teste_mantido);
    }

    return 0;
}
