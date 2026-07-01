#include "telemetry_codec.h"

#include <stddef.h>

uint8_t telemetry_encode_mains_rail(uint32_t mains_mv, bool mains_present)
{
    uint32_t encoded;

    if (!mains_present || mains_mv < TELEMETRY_MAINS_RAIL_BASE_MV) {
        return 0;
    }

    encoded = (mains_mv - TELEMETRY_MAINS_RAIL_BASE_MV) / TELEMETRY_MAINS_RAIL_STEP_MV;
    if (encoded > 255u) {
        encoded = 255u;
    }

    return (uint8_t)encoded;
}

uint8_t telemetry_encode_vbat_encoded(uint32_t battery_mv)
{
    if (battery_mv < TELEMETRY_VBAT_ENCODED_BASE_MV) {
        return 0;
    }

    uint32_t encoded =
        (battery_mv - TELEMETRY_VBAT_ENCODED_BASE_MV) / TELEMETRY_VBAT_ENCODED_STEP_MV;
    if (encoded > 255u) {
        encoded = 255u;
    }

    return (uint8_t)encoded;
}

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

static uint8_t snapshot_status_flags(const telemetry_snapshot_t *snapshot)
{
    uint8_t flags = 0;

    if (snapshot == NULL) {
        return 0;
    }

    if (snapshot->mains_present) {
        flags |= TELEMETRY_FLAG_MAINS_PRESENT;
    }
    if (snapshot->load_on) {
        flags |= TELEMETRY_FLAG_LOAD_ON;
    }
    if (snapshot->panic_active) {
        flags |= TELEMETRY_FLAG_PANIC_ACTIVE;
    }
    if (snapshot->led_status) {
        flags |= TELEMETRY_FLAG_LED_STATUS;
    }
    if (snapshot->led_battery) {
        flags |= TELEMETRY_FLAG_LED_BATTERY;
    }
    if (snapshot->led_load) {
        flags |= TELEMETRY_FLAG_LED_LOAD;
    }
    if (snapshot->mode_battery) {
        flags |= TELEMETRY_FLAG_MODE_BATTERY;
    }
    if (snapshot->discharge_session_end) {
        flags |= TELEMETRY_FLAG_DISCHARGE_SESSION_END;
    }

    return flags;
}

size_t telemetry_encode(const telemetry_snapshot_t *snapshot,
                        uint8_t *out, size_t capacidade)
{
    if (snapshot == NULL || out == NULL || capacidade < TELEMETRY_FRAME_SIZE) {
        return 0;
    }

    uint8_t payload[TELEMETRY_PAYLOAD_SIZE];
    payload[0] = snapshot->product_id;
    payload[1] = snapshot_status_flags(snapshot);
    payload[2] = snapshot->battery_pct;
    if (snapshot->mode_battery) {
        payload[3] = snapshot->vbat_encoded;
    } else {
        payload[3] = snapshot->mains_rail;
    }

    out[0] = checksum_calc(payload, TELEMETRY_PAYLOAD_SIZE);
    out[1] = payload[0];
    out[2] = payload[1];
    out[3] = payload[2];
    out[4] = payload[3];

    crypt(out, TELEMETRY_FRAME_SIZE);
    return TELEMETRY_FRAME_SIZE;
}
