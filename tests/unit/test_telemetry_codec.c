#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "telemetry.h"
#include "telemetry_codec.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FALHA %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void assert_gateway_decodifica(const uint8_t *frame, size_t tamanho,
                                      uint8_t id_esperado, uint8_t flags_esperadas, uint8_t pct_esperado)
{
    ASSERT(tamanho == TELEMETRY_FRAME_SIZE);

    uint8_t buf[TELEMETRY_FRAME_SIZE];
    memcpy(buf, frame, tamanho);
    crypt(buf, (uint16_t)tamanho);

    uint8_t cs = checksum_calc(&buf[1], TELEMETRY_PAYLOAD_SIZE);
    ASSERT(cs == buf[0]);
    ASSERT(buf[1] == id_esperado);
    ASSERT(buf[2] == flags_esperadas);
    ASSERT(buf[3] == pct_esperado);
}

int main(void)
{
    luminaire_state_t state;

    memset(&state, 0, sizeof(state));
    state.mode = OPERATING_MODE_AC_ACTIVE;
    state.mains = MAINS_STATE_PRESENT;
    state.load = LOAD_STATE_OFF;

    telemetry_snapshot_t snapshot;
    telemetry_snapshot_build(&snapshot, &state, 6700);
    ASSERT(snapshot.product_id == 4);
    ASSERT(snapshot.mains_present == true);
    ASSERT(snapshot.load_on == false);
    ASSERT(snapshot.battery_pct == 100);

    uint8_t frame[TELEMETRY_FRAME_SIZE];
    size_t n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodifica(frame, n, 4, TELEMETRY_FLAG_MAINS_PRESENT, 100);

    ASSERT(frame[0] == (uint8_t)~0x97);
    ASSERT(frame[1] == (uint8_t)~0x04);
    ASSERT(frame[2] == (uint8_t)~0x01);
    ASSERT(frame[3] == (uint8_t)~0x64);

    memset(&state, 0, sizeof(state));
    state.mode = OPERATING_MODE_BATTERY_EMERGENCY;
    state.mains = MAINS_STATE_ABSENT;
    state.load = LOAD_STATE_OFF;
    telemetry_snapshot_build(&snapshot, &state, 6050);
    ASSERT(snapshot.mains_present == false);
    ASSERT(snapshot.load_on == false);
    ASSERT(snapshot.battery_pct == 50);
    n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodifica(frame, n, 4, 0, 50);

    memset(&state, 0, sizeof(state));
    state.mains = MAINS_STATE_PRESENT;
    state.load = LOAD_STATE_ON;
    telemetry_snapshot_build(&snapshot, &state, 5400);
    ASSERT(snapshot.battery_pct == 0);
    n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodifica(frame, n,
                              4, TELEMETRY_FLAG_MAINS_PRESENT | TELEMETRY_FLAG_LOAD_ON, 0);

    ASSERT(telemetry_encode(&snapshot, frame, 2) == 0);
    ASSERT(telemetry_encode(NULL, frame, sizeof(frame)) == 0);

    telemetry_trigger_t a = telemetry_trigger_from_state(&state);
    telemetry_trigger_t b = a;
    ASSERT(telemetry_trigger_changed(&a, &b) == false);
    b.load = LOAD_STATE_OFF;
    ASSERT(telemetry_trigger_changed(&a, &b) == true);

    printf("test_telemetry_codec: OK\n");
    return 0;
}
