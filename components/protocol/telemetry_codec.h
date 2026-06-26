#ifndef CODEC_TELEMETRY_H
#define CODEC_TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "telemetry.h"

#define TELEMETRY_PAYLOAD_SIZE 4
#define TELEMETRY_FRAME_SIZE   (TELEMETRY_PAYLOAD_SIZE + 1)

#define TELEMETRY_FLAG_MAINS_PRESENT  0x01u
#define TELEMETRY_FLAG_LOAD_ON        0x02u
#define TELEMETRY_FLAG_PANIC_ACTIVE   0x04u
#define TELEMETRY_FLAG_LED_STATUS     0x08u
#define TELEMETRY_FLAG_LED_BATTERY     0x10u
#define TELEMETRY_FLAG_LED_LOAD       0x20u
#define TELEMETRY_FLAG_MODE_BATTERY   0x40u

#define TELEMETRY_MAINS_RAIL_BASE_MV  8000u
#define TELEMETRY_MAINS_RAIL_STEP_MV  16u

uint8_t telemetry_encode_mains_rail(uint32_t mains_mv, bool mains_present);

size_t telemetry_encode(const telemetry_snapshot_t *snapshot,
                        uint8_t *out, size_t capacidade);

uint8_t checksum_calc(const uint8_t *dados, uint8_t tamanho);

void crypt(uint8_t *dados, uint16_t tamanho);

#endif
