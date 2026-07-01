#ifndef PLATFORM_TICK_H
#define PLATFORM_TICK_H

#include <stdint.h>

void platform_tick_init(void);
void platform_tick_wait(void);
uint32_t platform_millis(void);

#ifdef DP_LUMEN_PLATFORM_STUB
void platform_tick_stub_advance_ms(uint32_t ms);
#endif

#endif
