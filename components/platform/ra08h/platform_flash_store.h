#ifndef PLATFORM_FLASH_STORE_H
#define PLATFORM_FLASH_STORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

bool platform_flash_store_init(void);

bool platform_flash_store_read(uint8_t *buf, size_t len);

bool platform_flash_store_write(const uint8_t *buf, size_t len);

#endif
