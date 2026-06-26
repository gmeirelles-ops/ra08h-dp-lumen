#include "diag_config.h"
#include "platform_uart.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#ifndef DP_LUMEN_PLATFORM_STUB
#include "tremo_gpio.h"
#include "tremo_uart.h"
#else
#include <stdio.h>
#endif

#ifndef CONFIG_DEBUG_UART
#define CONFIG_DEBUG_UART UART0
#endif

/* Evita travar o loop principal se o host USB não drenar o UART a tempo. */
#define UART_TX_FIFO_WAIT_MAX  2000U
#define UART_WRITE_MAX_BYTES   128U

void platform_uart_init(void)
{
#ifndef DP_LUMEN_PLATFORM_STUB
    gpio_set_iomux(GPIOB, GPIO_PIN_0, 1);
    gpio_set_iomux(GPIOB, GPIO_PIN_1, 1);

    uart_config_t uart_config;
    uart_config_init(&uart_config);
    uart_config.baudrate = UART_BAUDRATE_115200;
    uart_init(CONFIG_DEBUG_UART, &uart_config);
    uart_cmd(CONFIG_DEBUG_UART, ENABLE);
#endif
}

void platform_boot_log(const char *module)
{
#ifdef DP_LUMEN_BOOT_LOG
    char linha[72];

    if (module == NULL) {
        return;
    }

    snprintf(linha, sizeof(linha), "DP-LUMEN BOOT module=%s ok\r\n", module);
    platform_uart_write(linha, strlen(linha));
#else
    (void)module;
#endif
}

#ifndef DP_LUMEN_PLATFORM_STUB
static bool uart_try_send_byte(uint8_t byte)
{
    uint32_t spins = UART_TX_FIFO_WAIT_MAX;

    while (uart_get_flag_status(CONFIG_DEBUG_UART, UART_FLAG_TX_FIFO_FULL) == SET) {
        if (spins-- == 0U) {
            return false;
        }
    }

    uart_send_data(CONFIG_DEBUG_UART, byte);
    return true;
}
#endif

void platform_uart_write(const char *dados, size_t tamanho)
{
    if (dados == NULL || tamanho == 0) {
        return;
    }

#ifdef DP_LUMEN_PLATFORM_STUB
    fwrite(dados, 1, tamanho, stdout);
    fflush(stdout);
#else
    size_t offset = 0;

    while (offset < tamanho) {
        size_t chunk = tamanho - offset;

        if (chunk > UART_WRITE_MAX_BYTES) {
            chunk = UART_WRITE_MAX_BYTES;
        }

        for (size_t i = 0; i < chunk; i++) {
            if (!uart_try_send_byte((uint8_t)dados[offset + i])) {
                return;
            }
        }

        offset += chunk;
    }
#endif
}
