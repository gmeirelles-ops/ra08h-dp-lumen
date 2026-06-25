#ifndef PLATFORM_UART_H
#define PLATFORM_UART_H

#include <stddef.h>

void platform_uart_init(void);
void platform_uart_write(const char *dados, size_t tamanho);

/* Log de boot: só funciona após platform_uart_init(). */
void platform_boot_log(const char *module);

#endif
