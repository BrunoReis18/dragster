#ifndef OTA_SERVER_H
#define OTA_SERVER_H

#include <stdint.h>
#include <stdbool.h>

/*
 * OTA Update Server for Dragster 2026
 *
 * Listens on TCP port 4243 for incoming firmware updates. Writes the
 * received image into the inactive A/B partition (discovered at
 * runtime via the RP2350 bootrom) and reboots via
 * REBOOT_TYPE_FLASH_UPDATE so the bootrom picks up the new image.
 *
 * Protocol:
 *   Client sends:
 *     [4 bytes] magic    = "OTA\n" (0x4F54410A)
 *     [4 bytes] fw_size  = firmware size in bytes, network order
 *     [N bytes] firmware = raw partition image (RP2350 IMAGE_DEF + code)
 *
 *   Server responds:
 *     "OK\n"           on success (then reboots into the new image)
 *     "ERR <reason>\n" on failure
 *
 * Hash validation is handled by the bootrom — the new image must carry
 * a valid embedded SHA-256 (pico-sdk does this by default). No CRC32
 * is required in the protocol.
 */

#define OTA_TCP_PORT       4243
#define OTA_MAGIC          0x4F54410A   /* "OTA\n" */

/*
 * Initialize the OTA server. Call after Wi-Fi is connected and lwIP
 * is running. Returns 0 on success, -1 on failure.
 */
int ota_server_init(void);

/*
 * Confirm the currently running firmware as healthy. If this boot was
 * a TBYB boot (the bootrom started us provisionally), this clears the
 * TBYB flag via rom_explicit_buy() so future boots keep this image.
 * If the TBYB flag is not set, this is a no-op.
 *
 * Call after all critical init (WiFi, IMU, VESC) has completed.
 * Skipping this call — or crashing before it runs — causes the bootrom
 * to revert to the previous image on the next reset.
 */
void ota_confirm_boot(void);

#endif
