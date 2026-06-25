#include "telemetry_codec.h"

#include <stddef.h>

uint8_t checksum_calc(const uint8_t *dados, uint8_t tamanho)
{
    uint8_t soma = 0;

    if (dados == NULL) {
        return 0;
    }

    for (uint8_t i = 0; i < tamanho; i++) {
        soma += dados[i];
    }

    soma = ~soma;
    soma++;
    return soma;
}

void crypt(uint8_t *dados, uint16_t tamanho)
{
    if (dados == NULL) {
        return;
    }

    for (uint16_t i = 0; i < tamanho; i++) {
        dados[i] = (uint8_t)(~dados[i]);
    }
}

size_t telemetry_encode(const telemetry_snapshot_t *snapshot,
                            uint8_t *out, size_t capacidade)
{
    if (snapshot == NULL || out == NULL || capacidade < TELEMETRY_FRAME_SIZE) {
        return 0;
    }

    uint8_t payload[TELEMETRY_PAYLOAD_SIZE];
    payload[0] = snapshot->product_id;

    uint8_t flags = 0;
    if (snapshot->mains_present) {
        flags |= TELEMETRY_FLAG_MAINS_PRESENT;
    }
    if (snapshot->load_on) {
        flags |= TELEMETRY_FLAG_LOAD_ON;
    }
    payload[1] = flags;
    payload[2] = snapshot->battery_pct;

    out[0] = checksum_calc(payload, TELEMETRY_PAYLOAD_SIZE);
    out[1] = payload[0];
    out[2] = payload[1];
    out[3] = payload[2];

    crypt(out, TELEMETRY_FRAME_SIZE);
    return TELEMETRY_FRAME_SIZE;
}
