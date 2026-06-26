#ifndef DIAG_CONFIG_H
#define DIAG_CONFIG_H

/*
 * UART monitor logging — edit this file and rebuild:
 *   bash scripts/ra08h-action.sh build
 *
 * Uncomment DP_LUMEN_MONITOR_LOG for product lines + DBG heartbeat on the monitor.
 * Uncomment DP_LUMEN_TRACE only for deep bench trace (very verbose).
 */
#define DP_LUMEN_MONITOR_LOG
/* #define DP_LUMEN_TRACE */

#ifdef DP_LUMEN_MONITOR_LOG
#define DP_LUMEN_UART_DEBUG 1
#define DP_LUMEN_LOOP_DEBUG 1
#define DP_LUMEN_BOOT_LOG     1
#endif

#endif
