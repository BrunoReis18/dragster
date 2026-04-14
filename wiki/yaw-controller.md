---
title: Yaw Controller
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets]
tags: [controller, yaw, lane-keeping, differential, core-research]
---

# Yaw Controller

Keeps the car heading straight and inside the 30 cm lane. Lane departure = disqualification, so this controller is safety-critical despite being simple.

## Why It's Needed

The car has no steering servo — heading correction is done entirely through **differential motor torque**. Any asymmetry in:
- Motor output (manufacturing variation, temperature)
- Tire grip (surface inconsistencies on lona PVC)
- Weight distribution (slight left/right imbalance)
- Fan-induced torques

...will cause the car to veer. At 17 m/s, even a 1° heading error accumulates ~3 cm/s of lateral drift. The lane is only 30 cm wide with ~15 cm margin on each side (minus car width). The car has to stay very straight.

## Sensor Input

Primary: **BMI088 gyroscope** — z-axis yaw rate (ω_z)

The gyroscope is the right sensor here:
- High bandwidth (>100 Hz useful)
- Directly measures what we want to control (yaw rate)
- No drift issue over a ~1 s race — gyro bias calibrated at startup

Secondary (future): **heading estimate from EKF** — integrated yaw angle (ψ)

## Control Law

### PD Controller on Yaw Rate

The simplest effective approach — drive yaw rate to zero:

```
ΔI_yaw = K_p_yaw · ω_z + K_d_yaw · (dω_z/dt)
```

Where:
- `ω_z` = yaw rate from IMU (positive = turning left)
- `dω_z/dt` = yaw acceleration (differentiated from gyro, or from IMU accel)
- `ΔI_yaw` = differential current added to left, subtracted from right

```
I_left  = I_longitudinal + ΔI_yaw
I_right = I_longitudinal - ΔI_yaw
```

Convention: positive ΔI_yaw → more left torque → corrects rightward drift.

### Why Not PID?

- **No integral term**: the race is ~1 s. Integral wind-up is a bigger risk than steady-state offset. If there's a consistent yaw bias, it's better to fix the mechanical cause than add an integrator.
- **P-only might be enough**: the D-term adds damping and prevents overshoot, but if the gyro signal is noisy, the derivative amplifies noise. Start with P-only, add D if oscillation is observed.

### Extended: Heading Hold

If the EKF provides an integrated heading estimate ψ:

```
ΔI_yaw = K_p_heading · ψ + K_p_yaw · ω_z
```

This adds proportional control on heading angle — pulls the car back to ψ=0 even if yaw rate is momentarily zero. More robust but requires good heading estimation.

## Gain Tuning Considerations

The yaw controller must be **gentle enough** not to cause one wheel to lose traction:

```
|ΔI_yaw| ≤ ΔI_max
```

Where ΔI_max is a fraction of I_longitudinal. If ΔI_yaw is too large, one wheel gets significantly more torque and may slip while the other has reduced torque and brakes slightly — creating a yaw moment in the wrong direction (snap oversteer).

**Rule of thumb**: limit ΔI_yaw to ~10-20% of I_longitudinal.

## Interaction with Longitudinal Controller

The yaw controller outputs ΔI_yaw which modifies the per-wheel current:

```
I_left  = max(0, I_cmd + ΔI_yaw)
I_right = max(0, I_cmd - ΔI_yaw)
```

During braking, the same logic applies but with brake current:
```
I_brake_left  = I_brake + ΔI_yaw_brake
I_brake_right = I_brake - ΔI_yaw_brake
```

**Priority**: if slip is detected on one wheel, the slip limiter takes precedence over yaw correction. Better to drift slightly than to spin out.

## Lane Departure Detection

The car starts aligned (from park mode). During the race, only inertial sensing is available (no camera for real-time lane tracking at speed). Lane departure is detected indirectly:

- Estimated lateral displacement: `y = ∫∫ a_y dt²` or `y = ∫ v · sin(ψ) dt`
- If |y| > y_warning (e.g., 8 cm): increase yaw correction aggressiveness
- If |y| > y_critical (e.g., 12 cm): something has gone wrong — log fault

This is imprecise due to IMU drift, but over a 1 s race it should be within a few cm.

## Update Rate

Same as longitudinal controller: **1 kHz** on Core 1. The gyro data from BMI088 arrives via interrupt on Core 0 at high rate.

## Tuning Parameters

| Parameter | Description | Starting Point |
|---|---|---|
| K_p_yaw | Proportional gain on yaw rate | 0.5–2.0 A/(rad/s) |
| K_d_yaw | Derivative gain on yaw acceleration | 0.01–0.05 A/(rad/s²) |
| K_p_heading | Proportional gain on heading angle | 5.0–20.0 A/rad |
| ΔI_max | Maximum differential current | 10–20% of I_longitudinal |
| y_warning | Lateral displacement warning | 80 mm |
| y_critical | Lateral displacement fault | 120 mm |

## Related Pages

- [[longitudinal-controller]] — provides I_cmd that yaw modifies
- [[ekf-state-estimator]] — provides ω_z, ψ, lateral estimates
- [[traction-control]] — slip limiter overrides yaw correction
- [[control-strategy]] — overall architecture
- [[competition-rules]] — lane departure = 0 points
