#ifndef TEST_SHIM_HARDWARE_FLASH_H
#define TEST_SHIM_HARDWARE_FLASH_H

/* Host-side test shim for pico-sdk's hardware/flash.h.
 * Replaces flash hardware with an in-RAM buffer so tune_params.c can
 * be compiled and exercised on the host. */

#include <stdint.h>
#include <string.h>

#define FLASH_SECTOR_SIZE 4096u
#define FLASH_PAGE_SIZE   256u

extern uint8_t  g_fake_flash[FLASH_SECTOR_SIZE];
extern uint32_t g_fake_flash_erase_calls;
extern uint32_t g_fake_flash_program_calls;

static inline void flash_range_erase(uint32_t offset, uint32_t size) {
    (void)offset;
    if (size <= FLASH_SECTOR_SIZE) {
        memset(g_fake_flash, 0xFF, size);
    }
    g_fake_flash_erase_calls++;
}

static inline void flash_range_program(uint32_t offset, const uint8_t *data, uint32_t size) {
    (void)offset;
    if (size <= FLASH_SECTOR_SIZE) {
        memcpy(g_fake_flash, data, size);
    }
    g_fake_flash_program_calls++;
}

#endif
