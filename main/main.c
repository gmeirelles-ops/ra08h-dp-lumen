#include "board_adc.h"
#include "board_gpio.h"
#include "battery_discharge_monitor.h"
#include "debounce.h"
#include "lora_radio.h"
#include "luminaire_sm.h"
#include "platform_init.h"
#include "platform_tick.h"
#include "platform_uart.h"
#include "platform_watchdog.h"
#include "telemetry.h"
#include "telemetry_codec.h"
#include "battery_profile_log.h"
#include "uart_diag.h"
#include "loop_diag.h"
#include "diag_trace.h"

#include <stdint.h>

/* Heartbeat de 15 min no tick de 50 ms (FR-019). */
#define TELEMETRY_TICKS_HEARTBEAT (15u * 60u * 1000u / 50u)
/* Suprime TX LoRa brevemente após queda de rede (FR-042). */
#define TELEMETRY_TICKS_SUPPRESS           40u
/* Após boot: aguardar before do 1º TX LoRa (evita brownout no tick 1). */
#define TELEMETRY_TICKS_SUPPRESS_BOOT      1200u
/* Reagenda TX quando condições de energia não permitem (FR-042). */
#define TELEMETRY_TICKS_RESCHEDULE_LORA     1200u
/* Aguarda após apagar lâmpada before de TX LoRa (pico de consumo). */
#define TELEMETRY_TICKS_AFTER_LOAD_OFF     200u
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
static battery_discharge_monitor_view_t s_monitor_view;
static bool s_force_session_uplink;

static bool telemetry_lora_budget_ok(const luminaire_state_t *state)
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
    return true;
}

static void telemetry_reschedule_lora(void)
{
    if (s_ticks_suppress_telemetry < TELEMETRY_TICKS_RESCHEDULE_LORA) {
        s_ticks_suppress_telemetry = TELEMETRY_TICKS_RESCHEDULE_LORA;
    }
}

static telemetry_trigger_t telemetry_trigger_effective(const luminaire_state_t *state,
                                                       uint32_t mains_mv)
{
    telemetry_trigger_t trigger = telemetry_trigger_from_state(state, mains_mv);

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

static void telemetry_service(const luminaire_state_t *state, uint32_t battery_mv,
                              uint32_t mains_mv, bool force_session_uplink)
{
    if (lora_radio_busy() || state == NULL) {
        return;
    }

    telemetry_trigger_t atual = telemetry_trigger_effective(state, mains_mv);
    bool mudou = telemetry_trigger_changed(&atual, &s_last_trigger);

    if (!force_session_uplink && !mudou && s_ticks_desde_tx < TELEMETRY_TICKS_HEARTBEAT) {
        return;
    }

    if (!force_session_uplink && !telemetry_lora_budget_ok(state)) {
        telemetry_reschedule_lora();
        return;
    }

    if (force_session_uplink && !telemetry_lora_budget_ok(state)) {
        s_force_session_uplink = true;
        telemetry_reschedule_lora();
        return;
    }

    telemetry_snapshot_t snapshot;
    telemetry_snapshot_build(&snapshot, state, battery_mv, mains_mv,
                             force_session_uplink);

    uint8_t frame[TELEMETRY_FRAME_SIZE];
    size_t tamanho = telemetry_encode(&snapshot, frame, sizeof(frame));

    if (tamanho > 0) {
        platform_watchdog_feed();
        if (lora_radio_send(frame, tamanho)) {
            uart_diag_set_lora_tx_fail(false);
            s_last_trigger = atual;
            s_ticks_desde_tx = 0;
            s_force_session_uplink = false;
            telemetry_reschedule_lora();
        } else {
            uart_diag_set_lora_tx_fail(true);
            if (force_session_uplink) {
                s_force_session_uplink = true;
            }
            telemetry_reschedule_lora();
        }
    } else {
        if (force_session_uplink) {
            s_force_session_uplink = true;
        }
        telemetry_reschedule_lora();
    }
}

int main(void)
{
    board_adc_readings_t adc;
    bool raw_pwr;
    bool raw_tst;

    platform_init();
    platform_tick_init();

    board_gpio_init();

    board_adc_init();

    uart_diag_init();
    battery_profile_log_init();
    diag_trace_init();

    loop_diag_init();

    lora_radio_init();
    platform_watchdog_feed();

    debounce_init(&s_deb_power);
    debounce_set_ticks(&s_deb_power, DEBOUNCE_TICKS_POWER);

    debounce_init(&s_deb_test);

    board_adc_boot_warmup(&adc);
    platform_watchdog_feed();

    raw_pwr = board_gpio_read_btn_power();
    raw_tst = board_gpio_read_btn_test();
    diag_trace_boot_adc(&adc, raw_pwr, raw_tst);

    luminaire_sm_init(&s_state, adc.mains_present, adc.battery_mv);

    battery_discharge_monitor_init();
    s_monitor_view = *battery_discharge_monitor_current_view();

    luminaire_sm_apply_outputs(&s_state);
    platform_watchdog_feed();
    diag_trace_outputs(s_state.load == LOAD_STATE_ON,
                         s_state.led_status,
                         s_state.led_battery,
                         s_state.led_load);
    

    uart_diag_poll(&s_state, DIAG_BTN_NONE, adc.mains_sense_mv, adc.battery_mv,
                   &s_monitor_view);
    

    s_last_trigger = telemetry_trigger_from_state(&s_state, adc.mains_mv);
    s_ticks_desde_tx = 0;
    s_mains_present_prev = adc.mains_present;
    s_ticks_suppress_telemetry = TELEMETRY_TICKS_SUPPRESS_BOOT;
    s_tick_loop = 0;
    s_ticks_since_load_off = TELEMETRY_TICKS_AFTER_LOAD_OFF;
    s_load_on_prev = (s_state.load == LOAD_STATE_ON);
    s_telemetry_band_candidate = s_state.battery;
    s_band_stable_count = TELEMETRY_BAND_STABLE_TICKS;

    platform_watchdog_init();

    while (1) {
        platform_watchdog_feed();
        loop_diag_mark(LOOP_STAGE_WAIT);
        platform_tick_wait();
        loop_diag_check_stall();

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

        {
            battery_discharge_monitor_view_t tick_view;
            if (battery_discharge_monitor_tick(
                    s_state.mode == OPERATING_MODE_BATTERY_EMERGENCY,
                    s_state.load == LOAD_STATE_ON,
                    luminaire_sm_boot_grace_active(),
                    s_state.battery,
                    adc.battery_mv,
                    &tick_view)) {
                if (tick_view.session_ended && tick_view.last_session.valid) {
                    s_force_session_uplink = true;
                }
                s_monitor_view = tick_view;
            } else {
                s_monitor_view = *battery_discharge_monitor_current_view();
            }
        }

        telemetry_update_band_stability(&s_state);
        telemetry_update_load_window(&s_state);

        loop_diag_mark(LOOP_STAGE_UART);
        uart_diag_poll(&s_state, diag_btn, adc.mains_sense_mv, adc.battery_mv,
                       &s_monitor_view);
        battery_profile_log_tick(&s_state, &adc, &s_monitor_view);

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
            telemetry_service(&s_state, adc.battery_mv, adc.mains_mv, s_force_session_uplink);
            loop_diag_mark(LOOP_STAGE_TELEM_POST);
        }

        loop_diag_mark(LOOP_STAGE_END);
        loop_diag_tick_done();
        platform_watchdog_feed();
        s_tick_loop++;
        diag_trace_heartbeat(s_tick_loop, &adc, raw_pwr, raw_tst, &s_state);
        loop_diag_heartbeat(adc.mains_present, adc.mains_mv, adc.vbat_j3_mv,
                            lora_radio_busy(), s_ticks_suppress_telemetry,
                            botao_teste_mantido);
    }

    return 0;
}
