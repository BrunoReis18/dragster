---
title: EKF State Estimator
type: concept
created: 2026-04-06
updated: 2026-04-06
sources: ["Group Chat That's All Fun & Games.md", CAR_SPEC.md, assets]
tags: [ekf, state-estimation, imu, odometry, core-research]
---

# EKF State Estimator

An Extended Kalman Filter is **required regardless of which control method is used** (per team consensus). It fuses IMU and wheel odometry into a coherent state estimate.

## Inputs

| Source | Data | Rate |
|---|---|---|
| BMI088 IMU | 3-axis accel, 3-axis gyro | High (interrupt-driven on Core 0) |
| VESC odometry | Left/right wheel speed, accumulated distance | UART polling |

## Outputs

- Longitudinal speed (v)
- Accumulated distance (d)
- Longitudinal acceleration (a)
- Yaw rate (ω)
- **Slip estimate** (λ)

## Slip Indicator

From research screenshots, the recommended slip formula:

```
λ ≈ (r·ω_wheel - v̂) / max(|v̂|, ε)
```

Where v̂ is the EKF's current speed estimate. When |λ| gets large:
- **Increase the odometry measurement noise R** in the EKF
- This makes the IMU dominate during slip bursts
- Odometry pulls the estimate back when grip returns

This is an adaptive-R approach — the EKF trusts wheels when they have grip and trusts the IMU when they're slipping.

## IMU Calibration (from screenshots)

Before launch (during `armed` / `wait_for_start`):
- Keep car still for 0.5–1.0 s
- Average BMI088 gyro readings to get bias b_g
- Average accelerometer to get initial roll/pitch and mounting offset

## Runs on Core 0

The EKF prediction and update run on Core 0 (hard real-time):
- BMI088 interrupt → I2C read → attitude update → EKF prediction
- VESC data arrives → EKF odometry update

Core 1 consumes the state estimate for control decisions.

## Design Decisions Still Needed

- EKF state vector definition (minimal: [x, v, a, yaw, yaw_rate] or more?)
- Process noise Q tuning
- Measurement noise R tuning (especially the adaptive-R for slip)
- Update rate for VESC data vs IMU data
- Whether to include fan-induced forces in the process model

## Related Pages

- [[ekf-design-detail]] — detailed design: state vector, equations, adaptive-R, implementation code
- [[control-strategy]] — uses EKF outputs for all control decisions
- [[traction-control]] — slip estimate drives torque modulation
- [[software-architecture]] — Core 0/1 split
- [[car-specification]] — BMI088 and VESC details
