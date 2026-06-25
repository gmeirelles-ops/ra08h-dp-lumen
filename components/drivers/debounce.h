#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

#define DEBOUNCE_MS 50
#define DEBOUNCE_TICKS 1
#define DEBOUNCE_TICKS_POWER 4

typedef struct {
    bool pressionado_estavel;
    bool ultimo_bruto_pressionado;
    uint8_t ticks_estaveis;
    uint8_t ticks_necessarios;
} debounce_t;

void debounce_init(debounce_t *ar);
void debounce_set_ticks(debounce_t *ar, uint8_t ticks_necessarios);

/* Retorna true uma vez por pressão com antirruído (botão active-low). */
bool debounce_tick(debounce_t *ar, bool bruto_pressionado);

bool debounce_is_pressed(const debounce_t *ar);

#endif
