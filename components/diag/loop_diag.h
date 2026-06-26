#ifndef LOOP_DIAG_H
#define LOOP_DIAG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    LOOP_STAGE_INIT = 0,
    LOOP_STAGE_WAIT,
    LOOP_STAGE_ADC,
    LOOP_STAGE_MAINS_EDGE,
    LOOP_STAGE_DEBOUNCE,
    LOOP_STAGE_SM,
    LOOP_STAGE_GPIO,
    LOOP_STAGE_UART,
    LOOP_STAGE_LORA_PRE,
    LOOP_STAGE_LORA_POST,
    LOOP_STAGE_TELEM_PRE,
    LOOP_STAGE_TELEM_POST,
    LOOP_STAGE_END,
} loop_stage_t;

void loop_diag_init(void);

void loop_diag_mark(loop_stage_t estagio);

void loop_diag_tick_done(void);

/* Chamar no início de cada iteração do loop (após platform_tick_wait). */
void loop_diag_check_stall(void);

void loop_diag_heartbeat(bool mains_present, uint32_t trilho_mv, uint32_t battery_mv,
                         bool lora_ocupado, uint32_t ticks_suprimir_telem, bool teste_mantido);

#endif
