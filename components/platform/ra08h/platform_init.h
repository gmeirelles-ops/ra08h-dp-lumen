#ifndef PLATFORM_INIT_H
#define PLATFORM_INIT_H

#include <stdbool.h>
#include <stdint.h>

#include "board_pins.h"

void platform_init(void);
void platform_gpio_init(void);
bool platform_gpio_read(board_gpio_pin_t pino);
bool platform_gpio_is_high(board_gpio_pin_t pino);
void platform_gpio_write(board_gpio_pin_t pino, bool alto);
void platform_adc_init(void);
uint16_t platform_adc_read(board_gpio_pin_t pino);
uint32_t platform_adc_counts_to_input_mv(uint16_t contagens);

#endif
