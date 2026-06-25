#ifndef DIAG_TRACE_H
#define DIAG_TRACE_H

#include <stdbool.h>
#include <stdint.h>

#include "luminaire_sm.h"
#include "board_adc.h"

void diag_trace_init(void);

/* Snapshot após estabilização ADC (boot). */
void diag_trace_boot_adc(const board_adc_readings_t *adc, bool raw_pwr, bool raw_tst);

/* ADC / rede: emite quando mains_present, trilho ou bateria mudam. */
void diag_trace_adc(const board_adc_readings_t *adc, bool rede_poll_novo);

/* Borda 1→0 ou 0→1 na presença de rede. */
void diag_trace_mains_edge(bool rede_anterior, bool rede_atual);

/* Botões: emite quando nível bruto ou debounced muda. */
void diag_trace_buttons(bool raw_pwr, bool raw_tst, bool edge_pwr, bool held_tst);

/* Máquina de estados: emite quando modo, carga, faixa ou rede lógica mudam. */
void diag_trace_state(const luminaire_state_t *before, const luminaire_state_t *after,
                          diag_button_t diag_btn);

/* GPIO de saída: emite quando lampada/LEDs mudam. */
void diag_trace_outputs(bool lamp, bool led_rede, bool led_bateria, bool led_carga);

/* Heartbeat compacto (~2 s) para confirmar que o loop está vivo. */
void diag_trace_heartbeat(uint32_t tick, const board_adc_readings_t *adc,
                             bool raw_pwr, bool raw_tst, const luminaire_state_t *state);

#endif
