/* Tests for the crc32 helpers in lib/ota/flash_layout.h.
 *
 * The helpers implement the standard IEEE-802.3 / zlib polynomial
 * (0xEDB88320, reflected). Known vectors below match zlib.crc32(). */

#include "test_harness.h"
#include "flash_layout.h"

#include <string.h>

TEST(crc32_empty_is_zero) {
    TEST_ASSERT_EQ_UINT(crc32_compute((const uint8_t *)"", 0), 0u);
}

TEST(crc32_known_vectors) {
    /* zlib.crc32(b"123456789") == 0xCBF43926 */
    TEST_ASSERT_EQ_UINT(
        crc32_compute((const uint8_t *)"123456789", 9),
        0xCBF43926u);

    /* zlib.crc32(b"a") == 0xE8B7BE43 */
    TEST_ASSERT_EQ_UINT(
        crc32_compute((const uint8_t *)"a", 1),
        0xE8B7BE43u);

    /* zlib.crc32(b"The quick brown fox jumps over the lazy dog")
       == 0x414FA339 */
    const char *s = "The quick brown fox jumps over the lazy dog";
    TEST_ASSERT_EQ_UINT(
        crc32_compute((const uint8_t *)s, strlen(s)),
        0x414FA339u);
}

TEST(crc32_differs_for_small_perturbation) {
    uint32_t a = crc32_compute((const uint8_t *)"abcd", 4);
    uint32_t b = crc32_compute((const uint8_t *)"abce", 4);
    TEST_ASSERT(a != b);
}

TEST(crc32_streaming_matches_one_shot) {
    const uint8_t *data = (const uint8_t *)"hello world, this is dragster";
    uint32_t one_shot = crc32_compute(data, 29);
    uint32_t streamed = crc32_update(crc32_update(0, data, 10), data + 10, 19);
    TEST_ASSERT_EQ_UINT(one_shot, streamed);
}

int main(void) {
    TEST_RUN_ALL();
    return test_summary();
}
