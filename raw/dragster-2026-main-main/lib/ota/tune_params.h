#ifndef TUNE_PARAMS_H
#define TUNE_PARAMS_H

#include <stdint.h>
#include <stdbool.h>

/*
 * Live-tunable parameters for the Dragster 2026 control system.
 *
 * All parameters are stored in a single struct in RAM.
 * They can be changed at runtime via the tuning TCP server (port 4244)
 * and optionally persisted to a flash sector for reboot survival.
 *
 * Default values are set in tune_params_init() and represent
 * conservative starting points for track testing.
 */

typedef struct {
    /* ---- Slip control ---- */
    float lambda_accel;         /* Optimal slip ratio for acceleration (default: 0.08)  */
    float lambda_brake;         /* Optimal slip ratio for braking (default: -0.06)      */

    /* ---- Yaw controller ---- */
    float kp_yaw;               /* Yaw PD proportional gain (default: 5.0)              */
    float kd_yaw;               /* Yaw PD derivative gain (default: 0.5)                */
    float max_delta_rpm;        /* Max differential RPM for yaw correction (default: 500) */

    /* ---- Braking ---- */
    float d_switch_offset;      /* Offset added to computed d_switch in meters (default: 0.0)
                                   Positive = brake earlier, negative = brake later       */
    float brake_current_max;    /* Max braking current sent to VESC in amps (default: 30.0) */

    /* ---- Fan ---- */
    float fan_duty;             /* Fan PWM duty cycle, 0.0–1.0 (default: 1.0)           */

    /* ---- VESC ---- */
    float vesc_current_max;     /* Max motor current in amps (default: 60.0)             */
    float wheel_radius;         /* Wheel radius in meters (default: 0.035)               */
    uint32_t motor_poles;       /* Motor pole pairs — for eRPM to RPM conversion (default: 7) */

    /* ---- EKF tuning ---- */
    float ekf_q_pos;            /* Process noise: position (default: 0.01)               */
    float ekf_q_vel;            /* Process noise: velocity (default: 0.1)                */
    float ekf_q_accel;          /* Process noise: acceleration (default: 1.0)            */
    float ekf_r_encoder;        /* Measurement noise: wheel encoder (default: 0.5)       */
    float ekf_r_imu;            /* Measurement noise: IMU accel (default: 2.0)           */

    /* ---- Race strategy ---- */
    float d_aim;                /* Target stop distance in meters (default: 10.3)        */
    uint32_t strategy;          /* 0 = all-out, 1 = brake-for-bonus (default: 1)         */

    /* ---- Safety ---- */
    float slip_abort_threshold; /* Abort if |λ| exceeds this (default: 0.5)              */
    float max_race_time_ms;     /* Abort if race exceeds this time (default: 3000.0)     */

} tune_params_t;

/*
 * Parameter table entry — maps a name string to a field in the struct.
 * Used by the tuning server to look up parameters by name.
 */
typedef struct {
    const char *name;           /* Parameter name (e.g., "lambda_accel")    */
    uint32_t   offset;          /* Byte offset into tune_params_t           */
    char       type;            /* 'f' = float, 'u' = uint32_t             */
    const char *description;    /* Human-readable description               */
} param_entry_t;

/* Global parameter instance — read from any core, write only via tuning server */
extern volatile tune_params_t g_params;

/* Initialize all parameters to defaults */
void tune_params_init(void);

/* Parameter table for name-based lookup */
extern const param_entry_t PARAM_TABLE[];
extern const uint32_t PARAM_COUNT;

/* Save current parameters to flash (persists across reboots) */
void tune_params_save(void);

/* Load parameters from flash (called at startup after init) */
bool tune_params_load(void);

#endif /* TUNE_PARAMS_H */
