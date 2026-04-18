/*
 * Tunable parameter storage — Dragster 2026
 *
 * Stores all tuning parameters in a single global struct.
 * Provides name-based lookup, flash persistence, and default initialization.
 */

#include "tune_params.h"
#include "flash_layout.h"

#include "hardware/flash.h"
#include "hardware/sync.h"

#include <stddef.h>
#include <string.h>
#include <stdio.h>

#define PARAMS_MAGIC         0x5455454Eu   /* "TUNE" */

typedef struct {
    uint32_t magic;
    uint32_t version;
    tune_params_t params;
    uint32_t crc;
} params_flash_t;

/* ---- Global instance ---- */
volatile tune_params_t g_params;

/* ---- Parameter table ---- */
#define ENTRY(field, typ, desc) \
    { #field, offsetof(tune_params_t, field), typ, desc }

const param_entry_t PARAM_TABLE[] = {
    /* Slip control */
    ENTRY(lambda_accel,         'f', "Acceleration slip ratio target"),
    ENTRY(lambda_brake,         'f', "Braking slip ratio target (negative)"),

    /* Yaw controller */
    ENTRY(kp_yaw,               'f', "Yaw PD proportional gain"),
    ENTRY(kd_yaw,               'f', "Yaw PD derivative gain"),
    ENTRY(max_delta_rpm,        'f', "Max differential RPM for yaw"),

    /* Braking */
    ENTRY(d_switch_offset,      'f', "Offset to d_switch in meters (+early/-late)"),
    ENTRY(brake_current_max,    'f', "Max braking current (A)"),

    /* Fan */
    ENTRY(fan_duty,             'f', "Fan PWM duty 0.0-1.0"),

    /* VESC */
    ENTRY(vesc_current_max,     'f', "Max motor current (A)"),
    ENTRY(wheel_radius,         'f', "Wheel radius (m)"),
    ENTRY(motor_poles,          'u', "Motor pole pairs"),

    /* EKF */
    ENTRY(ekf_q_pos,            'f', "EKF process noise: position"),
    ENTRY(ekf_q_vel,            'f', "EKF process noise: velocity"),
    ENTRY(ekf_q_accel,          'f', "EKF process noise: acceleration"),
    ENTRY(ekf_r_encoder,        'f', "EKF measurement noise: encoder"),
    ENTRY(ekf_r_imu,            'f', "EKF measurement noise: IMU"),

    /* Race strategy */
    ENTRY(d_aim,                'f', "Target stop distance (m)"),
    ENTRY(strategy,             'u', "0=all-out, 1=brake-for-bonus"),

    /* Safety */
    ENTRY(slip_abort_threshold, 'f', "Abort if |lambda| exceeds this"),
    ENTRY(max_race_time_ms,     'f', "Abort if race exceeds this (ms)"),
};

const uint32_t PARAM_COUNT = sizeof(PARAM_TABLE) / sizeof(PARAM_TABLE[0]);

/* ---- Defaults ---- */

void tune_params_init(void) {
    tune_params_t defaults = {
        /* Slip control */
        .lambda_accel         = 0.08f,
        .lambda_brake         = -0.06f,

        /* Yaw controller */
        .kp_yaw               = 5.0f,
        .kd_yaw               = 0.5f,
        .max_delta_rpm        = 500.0f,

        /* Braking */
        .d_switch_offset      = 0.0f,
        .brake_current_max    = 30.0f,

        /* Fan */
        .fan_duty             = 1.0f,

        /* VESC */
        .vesc_current_max     = 60.0f,
        .wheel_radius         = 0.035f,
        .motor_poles           = 7,

        /* EKF */
        .ekf_q_pos            = 0.01f,
        .ekf_q_vel            = 0.1f,
        .ekf_q_accel          = 1.0f,
        .ekf_r_encoder        = 0.5f,
        .ekf_r_imu            = 2.0f,

        /* Race strategy */
        .d_aim                = 10.3f,
        .strategy             = 1,

        /* Safety */
        .slip_abort_threshold = 0.5f,
        .max_race_time_ms     = 3000.0f,
    };

    /* Copy to volatile global — use memcpy via non-volatile pointer */
    memcpy((void *)&g_params, &defaults, sizeof(tune_params_t));
}

/* ---- Flash persistence ---- */

void tune_params_save(void) {
    params_flash_t block;
    block.magic = PARAMS_MAGIC;
    block.version = 1;
    memcpy(&block.params, (const void *)&g_params, sizeof(tune_params_t));
    block.crc = crc32_compute((const uint8_t *)&block.params, sizeof(tune_params_t));

    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(PARAMS_FLASH_OFFSET, FLASH_SECTOR_SIZE);
    flash_range_program(PARAMS_FLASH_OFFSET, (const uint8_t *)&block, sizeof(params_flash_t));
    restore_interrupts(ints);

    printf("[TUNE] Parameters saved to flash\n");
}

bool tune_params_load(void) {
    const params_flash_t *block = (const params_flash_t *)PARAMS_FLASH_BASE;

    if (block->magic != PARAMS_MAGIC) {
        printf("[TUNE] No saved parameters found — using defaults\n");
        return false;
    }

    uint32_t expected_crc = crc32_compute((const uint8_t *)&block->params, sizeof(tune_params_t));
    if (block->crc != expected_crc) {
        printf("[TUNE] Saved parameters CRC mismatch — using defaults\n");
        return false;
    }

    memcpy((void *)&g_params, &block->params, sizeof(tune_params_t));
    printf("[TUNE] Parameters loaded from flash\n");
    return true;
}
