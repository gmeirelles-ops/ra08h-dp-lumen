#ifndef UART_DIAG_H
#define UART_DIAG_H

#include "luminaire_sm.h"

void uart_diag_init(void);

void uart_diag_poll(const luminaire_state_t *state, diag_button_t btn,
                    uint32_t mains_mv, uint32_t battery_mv);

#endif
