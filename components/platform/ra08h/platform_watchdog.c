#include "platform_watchdog.h"

#ifndef DP_LUMEN_PLATFORM_STUB

#include <stdio.h>
#include <string.h>

#include "tremo_iwdg.h"
#include "tremo_rcc.h"
#include "tremo_regs.h"

#include "platform_uart.h"

/* ~8 s at LSI — same as SDK iwdg_example (prescaler 256, reload 0x3FF). */
#define IWDG_RELOAD_VALUE 0x3FFu

static const char *reset_reason_text(uint32_t sr)
{
    if (sr & RCC_RST_SR_IWDG_RESET_SR) {
        return "iwdg";
    }
    if (sr & RCC_RST_SR_WDG_RESET_SR) {
        return "wdg";
    }
    if (sr & RCC_RST_SR_BOR_RESET_SR) {
        return "bor";
    }
    if (sr & RCC_RST_SR_CPU_RESET_SR) {
        return "cpu";
    }
    if (sr & RCC_RST_SR_SEC_RESET_SR) {
        return "sec";
    }
    if (sr & RCC_RST_SR_EFC_RESET_SR) {
        return "efc";
    }
    if (sr & RCC_RST_SR_STANDBY_RESET_SR) {
        return "standby";
    }
    return "power_on";
}

void platform_watchdog_init(void)
{
    rcc_enable_peripheral_clk(RCC_PERIPHERAL_IWDG, true);
    iwdg_init(true);
    iwdg_set_prescaler(IWDG_PRESCALER_256);
    iwdg_set_reload(IWDG_RELOAD_VALUE);
    iwdg_start();
}

void platform_watchdog_feed(void)
{
    iwdg_reload();
}

void platform_reset_reason_log(void)
{
    char linha[96];
    uint32_t sr = RCC->RST_SR;
    const char *reason = reset_reason_text(sr);

    snprintf(linha, sizeof(linha),
             "DP-LUMEN BOOT reset_reason=%s rst_sr=0x%02lx\r\n",
             reason,
             (unsigned long)(sr & 0xFFu));
    platform_uart_write(linha, strlen(linha));
}

#else

void platform_watchdog_init(void)
{
}

void platform_watchdog_feed(void)
{
}

void platform_reset_reason_log(void)
{
}

#endif
