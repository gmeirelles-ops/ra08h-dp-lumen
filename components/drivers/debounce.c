#include "debounce.h"

#include <stddef.h>

void debounce_init(debounce_t *ar)
{
    if (ar == NULL) {
        return;
    }

    ar->pressionado_estavel = false;
    ar->ultimo_bruto_pressionado = false;
    ar->ticks_estaveis = 0;
    ar->ticks_necessarios = DEBOUNCE_TICKS;
}

void debounce_set_ticks(debounce_t *ar, uint8_t ticks_necessarios)
{
    if (ar == NULL || ticks_necessarios == 0) {
        return;
    }

    ar->ticks_necessarios = ticks_necessarios;
}

bool debounce_tick(debounce_t *ar, bool bruto_pressionado)
{
    bool borda_pressao = false;

    if (ar == NULL) {
        return false;
    }

    if (bruto_pressionado == ar->pressionado_estavel) {
        ar->ticks_estaveis = ar->ticks_necessarios;
    } else {
        if (bruto_pressionado == ar->ultimo_bruto_pressionado) {
            if (ar->ticks_estaveis < ar->ticks_necessarios) {
                ar->ticks_estaveis++;
            }
        } else {
            ar->ticks_estaveis = 1;
        }

        if (ar->ticks_estaveis >= ar->ticks_necessarios) {
            if (bruto_pressionado && !ar->pressionado_estavel) {
                borda_pressao = true;
            }
            ar->pressionado_estavel = bruto_pressionado;
        }
    }

    ar->ultimo_bruto_pressionado = bruto_pressionado;
    return borda_pressao;
}

bool debounce_is_pressed(const debounce_t *ar)
{
    if (ar == NULL) {
        return false;
    }

    return ar->pressionado_estavel;
}
