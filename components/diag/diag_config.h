#ifndef DIAG_CONFIG_H
#define DIAG_CONFIG_H

/*
 * UART monitor logging — edit this file and rebuild:
 *   cd sdk/ra08h-dp-lumen && make
 *
 * Uncomment the line below to enable debug on the serial monitor (DBG heartbeat,
 * product state lines, verbose TRACE). Comment it out for a quiet monitor.
 */
/* #define DP_LUMEN_MONITOR_LOG */

#ifdef DP_LUMEN_MONITOR_LOG
#define DP_LUMEN_UART_DEBUG 1
#define DP_LUMEN_LOOP_DEBUG 1
#define DP_LUMEN_TRACE        1
#define DP_LUMEN_BOOT_LOG     1
#endif

#endif
