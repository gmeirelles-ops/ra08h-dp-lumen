#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "telemetry.h"
#include "telemetry_codec.h"

#define ASSERT(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        exit(1); \
    } \
} while (0)

static void assert_gateway_decodes(const uint8_t *frame, size_t tamanho,
                                   uint8_t id_expected, uint8_t flags_expected,
                                   uint8_t pct_expected, uint8_t rail_expected)
{
    ASSERT(tamanho == TELEMETRY_FRAME_SIZE);

    uint8_t buf[TELEMETRY_FRAME_SIZE];
    memcpy(buf, frame, tamanho);
    crypt(buf, (uint16_t)tamanho);

    uint8_t cs = checksum_calc(&buf[1], TELEMETRY_PAYLOAD_SIZE);
    ASSERT(cs == buf[0]);
    ASSERT(buf[1] == id_expected);
    ASSERT(buf[2] == flags_expected);
    ASSERT(buf[3] == pct_expected);
    ASSERT(buf[4] == rail_expected);
}

int main(void)
{
    luminaire_state_t state;
    telemetry_snapshot_t snapshot;
    uint8_t frame[TELEMETRY_FRAME_SIZE];
    size_t n;

    memset(&state, 0, sizeof(state));
    state.mode = OPERATING_MODE_AC_ACTIVE;
    state.mains = MAINS_STATE_PRESENT;
    state.load = LOAD_STATE_OFF;
    state.led_status = true;
    state.led_load = true;

    telemetry_snapshot_build(&snapshot, &state, 6700, 11000);
    ASSERT(snapshot.product_id == 4);
    ASSERT(snapshot.mains_present == true);
    ASSERT(snapshot.load_on == false);
    ASSERT(snapshot.battery_pct == 100);
    ASSERT(snapshot.led_status == true);
    ASSERT(snapshot.led_load == true);
    ASSERT(snapshot.mode_battery == false);
    ASSERT(snapshot.mains_rail == 187);

    n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodes(frame, n, 4,
                           TELEMETRY_FLAG_MAINS_PRESENT | TELEMETRY_FLAG_LED_STATUS |
                               TELEMETRY_FLAG_LED_LOAD,
                           100, 187);

    memset(&state, 0, sizeof(state));
    state.mode = OPERATING_MODE_BATTERY_EMERGENCY;
    state.mains = MAINS_STATE_ABSENT;
    state.load = LOAD_STATE_OFF;
    state.led_battery = true;

    telemetry_snapshot_build(&snapshot, &state, 5750, 0);
    ASSERT(snapshot.mains_present == false);
    ASSERT(snapshot.mode_battery == true);
    ASSERT(snapshot.led_battery == true);
    ASSERT(snapshot.mains_rail == 0);
    n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodes(frame, n, 4,
                           TELEMETRY_FLAG_LED_BATTERY | TELEMETRY_FLAG_MODE_BATTERY,
                           26, 0);

    memset(&state, 0, sizeof(state));
    state.mains = MAINS_STATE_PRESENT;
    state.load = LOAD_STATE_ON;
    state.led_status = true;
    telemetry_snapshot_build(&snapshot, &state, 5400, 10384);
    ASSERT(snapshot.battery_pct == 0);
    ASSERT(snapshot.mains_rail == 149);
    n = telemetry_encode(&snapshot, frame, sizeof(frame));
    assert_gateway_decodes(frame, n, 4,
                           TELEMETRY_FLAG_MAINS_PRESENT | TELEMETRY_FLAG_LOAD_ON |
                               TELEMETRY_FLAG_LED_STATUS,
                           0, 149);

    ASSERT(telemetry_encode_mains_rail(0, false) == 0);
    ASSERT(telemetry_encode_mains_rail(11000, true) == 187);
    ASSERT(telemetry_encode_mains_rail(7999, true) == 0);

    telemetry_trigger_t a = telemetry_trigger_from_state(&state, 10384);
    telemetry_trigger_t b = a;
    ASSERT(telemetry_trigger_changed(&a, &b) == false);
    b.led_battery = true;
    ASSERT(telemetry_trigger_changed(&a, &b) == true);
    b = a;
    b.mains_rail = (uint8_t)(a.mains_rail + TELEMETRY_MAINS_RAIL_TRIGGER_DELTA);
    ASSERT(telemetry_trigger_changed(&a, &b) == true);
    b = a;
    b.mains_rail = (uint8_t)(a.mains_rail + 1u);
    ASSERT(telemetry_trigger_changed(&a, &b) == false);

    ASSERT(telemetry_encode(&snapshot, frame, 4) == 0);
    ASSERT(telemetry_encode(NULL, frame, sizeof(frame)) == 0);

    printf("test_telemetry_codec: OK\n");
    return 0;
}
