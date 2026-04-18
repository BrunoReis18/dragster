/* Tests for lib/ota/tune_params.c — defaults, table consistency, save path.
 *
 * tune_params.c is compiled with host-side shims for hardware/flash.h
 * and hardware/sync.h; flash writes land in g_fake_flash (see shims/). */

#include "test_harness.h"
#include "tune_params.h"
#include "flash_layout.h"

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "hardware/flash.h"  /* for the shim externs */

uint8_t  g_fake_flash[FLASH_SECTOR_SIZE];
uint32_t g_fake_flash_erase_calls;
uint32_t g_fake_flash_program_calls;

/* ----- init / defaults ----- */

TEST(init_sets_expected_defaults) {
    tune_params_init();
    TEST_ASSERT_EQ_FLOAT(g_params.lambda_accel,         0.08f,   1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.lambda_brake,        -0.06f,   1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.kp_yaw,               5.0f,    1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.kd_yaw,               0.5f,    1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.max_delta_rpm,        500.0f,  1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.d_switch_offset,      0.0f,    1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.brake_current_max,    30.0f,   1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.fan_duty,             1.0f,    1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.vesc_current_max,     60.0f,   1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.wheel_radius,         0.035f,  1e-6);
    TEST_ASSERT_EQ_UINT (g_params.motor_poles,          7);
    TEST_ASSERT_EQ_FLOAT(g_params.d_aim,                10.3f,   1e-5);
    TEST_ASSERT_EQ_UINT (g_params.strategy,             1);
    TEST_ASSERT_EQ_FLOAT(g_params.slip_abort_threshold, 0.5f,    1e-6);
    TEST_ASSERT_EQ_FLOAT(g_params.max_race_time_ms,     3000.0f, 1e-6);
}

TEST(fan_duty_default_in_valid_range) {
    tune_params_init();
    TEST_ASSERT(g_params.fan_duty >= 0.0f);
    TEST_ASSERT(g_params.fan_duty <= 1.0f);
}

TEST(lambda_brake_is_negative) {
    tune_params_init();
    TEST_ASSERT(g_params.lambda_brake < 0.0f);
}

/* ----- PARAM_TABLE consistency ----- */

TEST(param_table_nonempty) {
    TEST_ASSERT(PARAM_COUNT > 0);
    TEST_ASSERT(PARAM_COUNT < 1000);   /* sanity */
}

TEST(param_table_entries_have_unique_names) {
    for (uint32_t i = 0; i < PARAM_COUNT; i++) {
        for (uint32_t j = i + 1; j < PARAM_COUNT; j++) {
            if (strcmp(PARAM_TABLE[i].name, PARAM_TABLE[j].name) == 0) {
                fprintf(stderr, "    duplicate param name: %s\n",
                        PARAM_TABLE[i].name);
                test_current_failures++;
            }
        }
    }
}

TEST(param_table_offsets_within_struct) {
    for (uint32_t i = 0; i < PARAM_COUNT; i++) {
        const param_entry_t *p = &PARAM_TABLE[i];
        TEST_ASSERT(p->offset + sizeof(uint32_t) <= sizeof(tune_params_t));
        TEST_ASSERT(p->type == 'f' || p->type == 'u');
        TEST_ASSERT(p->name != NULL);
        TEST_ASSERT(p->description != NULL);
    }
}

TEST(param_table_offset_for_known_field) {
    /* The table must point at the right struct field. Pick one that's
     * unlikely to move and verify the offset matches offsetof. */
    for (uint32_t i = 0; i < PARAM_COUNT; i++) {
        if (strcmp(PARAM_TABLE[i].name, "kp_yaw") == 0) {
            TEST_ASSERT_EQ_UINT(PARAM_TABLE[i].offset,
                                offsetof(tune_params_t, kp_yaw));
            TEST_ASSERT(PARAM_TABLE[i].type == 'f');
            return;
        }
    }
    fprintf(stderr, "    kp_yaw not found in PARAM_TABLE\n");
    test_current_failures++;
}

TEST(param_table_motor_poles_is_uint) {
    for (uint32_t i = 0; i < PARAM_COUNT; i++) {
        if (strcmp(PARAM_TABLE[i].name, "motor_poles") == 0) {
            TEST_ASSERT(PARAM_TABLE[i].type == 'u');
            TEST_ASSERT_EQ_UINT(PARAM_TABLE[i].offset,
                                offsetof(tune_params_t, motor_poles));
            return;
        }
    }
    fprintf(stderr, "    motor_poles not found in PARAM_TABLE\n");
    test_current_failures++;
}

/* ----- save path (exercises flash shim) ----- */

/* Mirrors the private struct in tune_params.c so we can inspect the
 * bytes the save path wrote into our fake flash sector. */
typedef struct {
    uint32_t magic;
    uint32_t version;
    tune_params_t params;
    uint32_t crc;
} params_flash_t;

TEST(save_writes_magic_and_crc_to_flash) {
    g_fake_flash_erase_calls   = 0;
    g_fake_flash_program_calls = 0;
    memset(g_fake_flash, 0x00, sizeof(g_fake_flash));

    tune_params_init();
    g_params.kp_yaw = 7.25f;
    tune_params_save();

    TEST_ASSERT_EQ_UINT(g_fake_flash_erase_calls,   1);
    TEST_ASSERT_EQ_UINT(g_fake_flash_program_calls, 1);

    const params_flash_t *block = (const params_flash_t *)g_fake_flash;
    TEST_ASSERT_EQ_UINT(block->magic, 0x5455454Eu);   /* "TUNE" */
    TEST_ASSERT_EQ_UINT(block->version, 1u);
    TEST_ASSERT_EQ_FLOAT(block->params.kp_yaw, 7.25f, 1e-6);

    uint32_t expected =
        crc32_compute((const uint8_t *)&block->params, sizeof(tune_params_t));
    TEST_ASSERT_EQ_UINT(block->crc, expected);
}

int main(void) {
    TEST_RUN_ALL();
    return test_summary();
}
