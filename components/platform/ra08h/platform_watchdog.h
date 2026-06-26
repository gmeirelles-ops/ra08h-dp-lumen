#ifndef PLATFORM_WATCHDOG_H
#define PLATFORM_WATCHDOG_H

void platform_watchdog_init(void);

void platform_watchdog_feed(void);

/* Log reset reason once at boot (after UART init). */
void platform_reset_reason_log(void);

#endif
