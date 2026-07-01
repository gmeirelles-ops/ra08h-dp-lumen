#ifndef DIAG_CONFIG_H
#define DIAG_CONFIG_H

/*
 * Build profiles (FR-053) — set via Makefile:
 *   DP_LUMEN_BUILD_PROFILE=release  (default) — product UART lines only
 *   DP_LUMEN_BUILD_PROFILE=bench    — adds LOOP_DEBUG stage heartbeats
 *
 * Manual override: uncomment DP_LUMEN_TRACE for deep trace (very verbose).
 */

#if defined(DP_LUMEN_BUILD_BENCH)
#define DP_LUMEN_MONITOR_LOG
#define DP_LUMEN_LOOP_DEBUG 1
#define DP_LUMEN_BOOT_LOG    1
#else
#define DP_LUMEN_MONITOR_LOG
#define DP_LUMEN_BOOT_LOG    1
#endif

/* #define DP_LUMEN_TRACE */

#ifdef DP_LUMEN_MONITOR_LOG
#define DP_LUMEN_UART_DEBUG 1
#define DP_LUMEN_PROFILE_LOG 1
#endif

#ifndef BATTERY_PROFILE_LOG_INTERVAL_MS
#define BATTERY_PROFILE_LOG_INTERVAL_MS 120000u
#endif

#endif
