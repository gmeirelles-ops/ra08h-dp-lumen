#ifndef DIAG_TRACE_H
#define DIAG_TRACE_H

#include <stdbool.h>
#include <stdint.h>

#include "luminaire_sm.h"
#include "board_adc.h"

void diag_trace_init(void);

void diag_trace_boot_adc(const board_adc_readings_t *adc, bool raw_pwr, bool raw_tst);

void diag_trace_adc(const board_adc_readings_t *adc, bool rede_poll_novo);

void diag_trace_mains_edge(bool rede_anterior, bool rede_atual);

void diag_trace_buttons(bool raw_pwr, bool raw_tst, bool edge_pwr, bool held_tst);

void diag_trace_state(const luminaire_state_t *before, const luminaire_state_t *after,
                      diag_button_t diag_btn);

void diag_trace_outputs(bool lamp, bool led_rede, bool led_bateria, bool led_carga);

void diag_trace_heartbeat(uint32_t tick, const board_adc_readings_t *adc,
                          bool raw_pwr, bool raw_tst, const luminaire_state_t *state);

#endif
