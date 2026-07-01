#include "lora_radio.h"
#include "platform_tick.h"

#include <assert.h>
#include <stdint.h>

int main(void)
{
    uint8_t frame[5] = {0x04, 0x00, 0x00, 0x00, 0x00};

    platform_tick_init();
    assert(!lora_radio_busy());

    assert(lora_radio_send(frame, sizeof(frame)));
    assert(lora_radio_busy());

    platform_tick_stub_advance_ms(2999);
    assert(lora_radio_busy());

    platform_tick_stub_advance_ms(1);
    assert(!lora_radio_busy());

    return 0;
}
