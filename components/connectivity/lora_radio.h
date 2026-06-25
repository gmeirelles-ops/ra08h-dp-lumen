#ifndef LORA_RADIO_H
#define LORA_RADIO_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

void lora_radio_init(void);

bool lora_radio_send(const uint8_t *frame, size_t tamanho);

void lora_radio_process(void);

bool lora_radio_busy(void);

#endif
