#include "loop_diag.h"

#include <stdio.h>
#include <string.h>

#include "platform_tick.h"
#include "platform_uart.h"

#define DIAG_LOOP_EMITIR_MS       1000
#define DIAG_LOOP_ESTAGIO_EMIT_MS 200

static const char *nome_estagio(loop_stage_t estagio)
{
    switch (estagio) {
    case LOOP_STAGE_INIT:
        return "init";
    case LOOP_STAGE_WAIT:
        return "wait";
    case LOOP_STAGE_ADC:
        return "adc";
    case LOOP_STAGE_MAINS_EDGE:
        return "mains_edge";
    case LOOP_STAGE_DEBOUNCE:
        return "debounce";
    case LOOP_STAGE_SM:
        return "sm";
    case LOOP_STAGE_GPIO:
        return "gpio";
    case LOOP_STAGE_UART:
        return "uart";
    case LOOP_STAGE_LORA_PRE:
        return "lora_pre";
    case LOOP_STAGE_LORA_POST:
        return "lora_pos";
    case LOOP_STAGE_TELEM_PRE:
        return "telem_pre";
    case LOOP_STAGE_TELEM_POST:
        return "telem_pos";
    case LOOP_STAGE_END:
        return "end";
    default:
        return "?";
    }
}

static loop_stage_t s_estagio;
static loop_stage_t s_estagio_emit_anterior;
static uint32_t s_ticks_loop;
static uint32_t s_ultimo_heartbeat_ms;
static uint32_t s_ultima_emissao_estagio_ms;

static void loop_diag_emit_full(const char *reason, bool mains_present, uint32_t mains_mv,
                                uint32_t vbat_mv, bool lora_busy,
                                uint32_t telem_suppress_ticks, bool test_held)
{
    char linha[192];

    snprintf(linha, sizeof(linha),
             "DP-LUMEN DBG reason=%s tick=%lu stage=%s mains=%d mains_mv=%u vbat_mv=%u "
             "lora_busy=%d telem_sup=%lu test_held=%d\r\n",
             reason,
             (unsigned long)s_ticks_loop,
             nome_estagio(s_estagio),
             mains_present ? 1 : 0,
             (unsigned)mains_mv,
             (unsigned)vbat_mv,
             lora_busy ? 1 : 0,
             (unsigned long)telem_suppress_ticks,
             test_held ? 1 : 0);

    platform_uart_write(linha, strlen(linha));
}

void loop_diag_init(void)
{
    s_estagio = LOOP_STAGE_INIT;
    s_estagio_emit_anterior = LOOP_STAGE_INIT;
    s_ticks_loop = 0;
    s_ultimo_heartbeat_ms = 0;
    s_ultima_emissao_estagio_ms = 0;
}

void loop_diag_mark(loop_stage_t estagio)
{
    s_estagio = estagio;
}

void loop_diag_tick_done(void)
{
    s_ticks_loop++;
}

void loop_diag_heartbeat(bool mains_present, uint32_t trilho_mv, uint32_t battery_mv,
                         bool lora_ocupado, uint32_t ticks_suprimir_telem, bool teste_mantido)
{
    uint32_t agora = platform_millis();
    bool estagio_mudou = (s_estagio != s_estagio_emit_anterior);
    bool heartbeat_devido = (agora - s_ultimo_heartbeat_ms) >= DIAG_LOOP_EMITIR_MS;
    bool log_estagio_devido = estagio_mudou &&
                              (agora - s_ultima_emissao_estagio_ms) >= DIAG_LOOP_ESTAGIO_EMIT_MS;

    if (log_estagio_devido &&
        (s_estagio == LOOP_STAGE_LORA_PRE || s_estagio == LOOP_STAGE_LORA_POST ||
         s_estagio == LOOP_STAGE_TELEM_PRE || s_estagio == LOOP_STAGE_TELEM_POST)) {
        loop_diag_emit_full("stage", mains_present, trilho_mv, battery_mv, lora_ocupado,
                            ticks_suprimir_telem, teste_mantido);
        s_ultima_emissao_estagio_ms = agora;
        s_estagio_emit_anterior = s_estagio;
    }

    if (heartbeat_devido) {
        loop_diag_emit_full("heartbeat", mains_present, trilho_mv, battery_mv, lora_ocupado,
                                ticks_suprimir_telem, teste_mantido);
        s_ultimo_heartbeat_ms = agora;
        s_estagio_emit_anterior = s_estagio;
    }
}
