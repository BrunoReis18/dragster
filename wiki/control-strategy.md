---
title: Control Strategy
type: concept
created: 2026-04-06
updated: 2026-04-07
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", assets]
tags: [control, strategy, launch, braking, core-research]
---

# Control Strategy

> **Deep dive**: [[control-deep-dive]] has the complete control system with math, numerical estimates, block diagrams, and implementation details. [[control-methods-comparison]] covers why this approach was chosen over MPC/MPCC.

This is Bruno's core research area. The control system must solve: launch as fast as possible, stay in lane, brake within 0.5 m of the finish.

## Architecture Summary

The team consensus is that full MPC/path planning is overkill for a straight 10 m sprint. The chosen approach:

1. **Precomputed [[speed-profile-calculator|1D time-optimal speed profile]]** — a [[bang-bang-control]] accelerate-brake trajectory
2. **[[longitudinal-controller]]** — feedforward + PI + slip limiter tracking the profile
3. **[[yaw-controller]]** — lightweight PD on gyro yaw rate for lane keeping
4. **[[ekf-state-estimator]]** — fuses BMI088 IMU + VESC wheel odometry into speed, distance, and slip estimates

## Race Phases

| Phase | State | Key Action |
|---|---|---|
| Pre-race | `park_mode` → `armed` → `wait_for_start` | Camera alignment, fan at 100% |
| Launch | `launch` | Max torque (current-limited), slip control |
| Acceleration | `traction_limited_accel` | Track speed profile, full fan downforce |
| Braking | `finish_approach` → `brake_to_stop` | Braking at d_switch, fan at max for grip |
| Post-run | `post_run` | Log dump, fan off |

## Dual-Core Split

**Core 0 — Hard real-time:** BMI088 I2C reads, EKF predict/update

**Core 1 — Control and housekeeping:** Slip controllers, yaw controller, race state machine, VESC command TX, logger

See [[software-architecture]] for full module structure.

## Calibration Process (from team discussion)

1. Find fan sweet spot percentage experimentally
2. Test multiple launches to find max torque without losing grip
3. Same for braking (expect lower limit — see [[weight-transfer-analysis]])
4. With those limits, compute optimal accelerate-brake profile
5. Tune on actual event track (distance may not be exactly 10.000 m)

## Related Pages

- [[control-deep-dive]] — complete architecture with math and controller designs
- [[control-methods-comparison]] — why FF+PI+Slip over MPC
- [[linear-mpc-implementation]] — upgrade path if stop precision is insufficient
- [[speed-profile-calculator]] — the precomputed trajectory
- [[traction-control]] — slip detection and torque modulation
- [[downforce-fan-system]] — fan integration with control
