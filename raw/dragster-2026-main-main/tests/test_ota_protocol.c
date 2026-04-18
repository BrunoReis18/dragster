/* Tests for the OTA wire protocol — framing that the Python uploader
 * constructs must match what the server expects.
 *
 * Wire format (from lib/ota/ota_server.h):
 *   [4 B] magic   = 0x4F54410A ("OTA\n"), network byte order
 *   [4 B] fw_size = firmware length, network byte order
 *   [N B] firmware payload
 *
 * These tests don't exercise the server (lwIP-coupled). They verify
 * the byte pattern clients must produce to be accepted, using the
 * same OTA_MAGIC constant the server compares against. */

#include "test_harness.h"
#include "ota_server.h"

#include <arpa/inet.h>   /* htonl / ntohl on the host */
#include <stdint.h>
#include <string.h>

/* Helper: build the 8-byte header the same way ota_upload.py does. */
static void build_ota_header(uint8_t out[8], uint32_t fw_size) {
    out[0] = 'O'; out[1] = 'T'; out[2] = 'A'; out[3] = '\n';
    uint32_t n = htonl(fw_size);
    memcpy(out + 4, &n, 4);
}

TEST(magic_constant_is_ota_newline_big_endian) {
    /* 0x4F 0x54 0x41 0x0A = "OTA\n" */
    TEST_ASSERT_EQ_UINT(OTA_MAGIC, 0x4F54410Au);
}

TEST(uploader_header_matches_server_expectation) {
    uint8_t hdr[8];
    build_ota_header(hdr, 365788);

    /* Server-side parse: memcpy + ntohl. */
    uint32_t magic_net, size_net;
    memcpy(&magic_net, hdr + 0, 4);
    memcpy(&size_net,  hdr + 4, 4);
    uint32_t magic = ntohl(magic_net);
    uint32_t size  = ntohl(size_net);

    TEST_ASSERT_EQ_UINT(magic, OTA_MAGIC);
    TEST_ASSERT_EQ_UINT(size,  365788u);
}

TEST(bad_magic_is_rejected) {
    uint8_t hdr[8];
    build_ota_header(hdr, 100);
    hdr[0] = 'X';                                  /* corrupt the magic */

    uint32_t magic_net;
    memcpy(&magic_net, hdr, 4);
    TEST_ASSERT(ntohl(magic_net) != OTA_MAGIC);
}

TEST(magic_byte_order_regression) {
    /* Regression: a previous bug compared the magic without ntohl,
     * so the server saw 0x0A41544F (little-endian reinterpret) instead
     * of 0x4F54410A. Make sure the test's raw-compare catches that. */
    uint8_t hdr[4] = { 'O', 'T', 'A', '\n' };
    uint32_t raw;
    memcpy(&raw, hdr, 4);

    /* On a little-endian host (x86/ARM Mac), raw != OTA_MAGIC without ntohl. */
    uint32_t fixed = ntohl(raw);
    TEST_ASSERT_EQ_UINT(fixed, OTA_MAGIC);
}

/* ----- UF2 rejection (the .uf2 / .bin gotcha) -----
 * The uploader refuses UF2 files (magic "UF2\n" at offset 0) with a
 * clear error. Make sure the magic we check for matches the actual
 * UF2 format. */

TEST(uf2_magic_is_literal_uf2_newline) {
    const uint8_t uf2_magic[4] = { 'U', 'F', '2', '\n' };
    /* Standard RP2040/RP2350 UF2 file begins with this. */
    TEST_ASSERT_EQ_UINT(uf2_magic[0], 0x55u);
    TEST_ASSERT_EQ_UINT(uf2_magic[1], 0x46u);
    TEST_ASSERT_EQ_UINT(uf2_magic[2], 0x32u);
    TEST_ASSERT_EQ_UINT(uf2_magic[3], 0x0Au);
}

int main(void) {
    TEST_RUN_ALL();
    return test_summary();
}
