#ifndef CODEC_TELEMETRY_H
#define CODEC_TELEMETRY_H

#include <stddef.h>
#include <stdint.h>

#include "telemetry.h"

#define TELEMETRY_PAYLOAD_SIZE 3
#define TELEMETRY_FRAME_SIZE   (TELEMETRY_PAYLOAD_SIZE + 1)

#define TELEMETRY_FLAG_MAINS_PRESENT 0x01u
#define TELEMETRY_FLAG_LOAD_ON   0x02u

size_t telemetry_encode(const telemetry_snapshot_t *snapshot,
                            uint8_t *out, size_t capacidade);

uint8_t checksum_calc(const uint8_t *dados, uint8_t tamanho);

void crypt(uint8_t *dados, uint16_t tamanho);

#endif
