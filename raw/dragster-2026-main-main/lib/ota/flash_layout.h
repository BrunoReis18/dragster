#ifndef FLASH_LAYOUT_H
#define FLASH_LAYOUT_H

#include <stdint.h>

/*
 * Flash layout (4 MB, RP2350 bootrom-managed A/B partition table):
 *   0x10000000 - 0x10001FFF   Partition Table  (8 KB, bootrom-owned)
 *   0x10002000 - 0x10003FFF   params           (8 KB, "data" partition)
 *   0x10004000 - 0x10201FFF   A                (2040 KB, rp2350-arm-s)
 *   0x10202000 - 0x103FFFFF   B                (2040 KB, linked to A)
 *
 * The OTA server discovers A/B partition offsets at runtime via the bootrom;
 * only the params partition address is hardcoded here.
 */

#define FLASH_BASE             0x10000000u

#define PARAMS_FLASH_BASE      0x10002000u
#define PARAMS_FLASH_OFFSET    (PARAMS_FLASH_BASE - FLASH_BASE)
#define PARAMS_FLASH_SIZE      (8u * 1024u)

static inline uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t len) {
    crc = ~crc;
    for (uint32_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (-(crc & 1u)));
        }
    }
    return ~crc;
}

static inline uint32_t crc32_compute(const uint8_t *data, uint32_t len) {
    return crc32_update(0, data, len);
}

#endif
