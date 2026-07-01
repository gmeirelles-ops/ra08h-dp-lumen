#include "platform_flash_store.h"

#include <string.h>

#ifndef DP_LUMEN_PLATFORM_STUB

#include "tremo_flash.h"
#include "platform_watchdog.h"

#define PLATFORM_FLASH_STORE_ADDR 0x0801F000u
#define PLATFORM_FLASH_STORE_SIZE 512u

bool platform_flash_store_init(void)
{
    return true;
}

bool platform_flash_store_read(uint8_t *buf, size_t len)
{
    if (buf == NULL || len == 0 || len > PLATFORM_FLASH_STORE_SIZE) {
        return false;
    }

    memcpy(buf, (const void *)PLATFORM_FLASH_STORE_ADDR, len);
    return true;
}

bool platform_flash_store_write(const uint8_t *buf, size_t len)
{
    if (buf == NULL || len == 0 || len > PLATFORM_FLASH_STORE_SIZE) {
        return false;
    }

    platform_watchdog_feed();
    if (flash_erase_page(PLATFORM_FLASH_STORE_ADDR) != 0) {
        return false;
    }
    platform_watchdog_feed();

    int32_t rc = flash_program_bytes(PLATFORM_FLASH_STORE_ADDR, (uint8_t *)buf, (uint32_t)len);
    platform_watchdog_feed();
    return rc == 0;
}

#else

static uint8_t s_stub_blob[256];
static bool s_stub_ready;

bool platform_flash_store_init(void)
{
    s_stub_ready = true;
    return true;
}

bool platform_flash_store_read(uint8_t *buf, size_t len)
{
    if (!s_stub_ready || buf == NULL || len == 0 || len > sizeof(s_stub_blob)) {
        return false;
    }

    memcpy(buf, s_stub_blob, len);
    return true;
}

bool platform_flash_store_write(const uint8_t *buf, size_t len)
{
    if (!s_stub_ready || buf == NULL || len == 0 || len > sizeof(s_stub_blob)) {
        return false;
    }

    memcpy(s_stub_blob, buf, len);
    return true;
}

#endif
