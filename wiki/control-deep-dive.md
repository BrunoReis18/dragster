---
title: Control System Deep Dive — Complete Architecture
type: synthesis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", assets]
tags: [control, synthesis, architecture, core-research]
---

# Control System Deep Dive

A complete map of the dragster's control system. This page ties together all the detailed analysis pages into one coherent picture.

## The Control Problem in One Sentence

Accelerate at the traction limit for 3.3 m, then brake at the (lower) traction limit for 7.2 m, while staying straight in a 30 cm lane — all in about 1 second.

## System Block Diagram

```
┌─────────────────────────────────────────────────────────────┐
│                    PRECOMPUTED (before race)                 │
│                                                             │
│  Parameters ──→ Speed Profile Calculator ──→ v_target(d)   │
│  (a_max, a_brake, D_stop)      ↑              a_target(d)  │
│                                 │              d_switch      │
│                    Tire Friction Model                       │
│                    Weight Transfer Analysis                  │
│                    Fan Ramp Strategy                         │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                    REAL-TIME (during race)                   │
│                                                             │
│  ┌──────────┐    ┌──────────────────┐    ┌──────────────┐  │
│  │ BMI088   │───→│  EKF             │───→│ Controllers  │  │
│  │ IMU      │    │  (Core 0)        │    │ (Core 1)     │  │
│  │ @1kHz    │    │                  │    │              │  │
│  └──────────┘    │ State:           │    │ Longitudinal │  │
│                  │  d, v, ψ, b_a,  │    │ Yaw          │  │
│  ┌──────────┐    │  b_g             │    │ Fan          │  │
│  │ VESC     │───→│                  │    │              │  │
│  │ Telemetry│    │ Derived:         │    └──────┬───────┘  │
│  │ @100Hz   │    │  λ (slip ratio)  │           │          │
│  └──────────┘    └──────────────────┘           ▼          │
│                                        ┌──────────────┐    │
│                                        │ VESC UART TX │    │
│                                        │ I_left       │    │
│                                        │ I_right      │    │
│                                        │ Fan PWM      │    │
│                                        └──────────────┘    │
└─────────────────────────────────────────────────────────────┘
```

## The Physics Chain

Everything flows from the tire contact patch:

```
Fan RPM → Downforce (F_fan) → Normal Force (F_z) → Traction Limit (μ·F_z)
                                     ↑
                              Weight Transfer (±m·a·h/L)
                                     ↑
                              Current acceleration
```

Key numbers (estimated, see [[tire-friction-model]]):

| Metric | With Fan (40 N) | Without Fan |
|---|---|---|
| Rear normal force (static) | 28.8 N | 8.8 N |
| Max acceleration | 46 m/s² (4.7g) | 14 m/s² (1.4g) |
| Max braking | 21 m/s² (2.1g) | 6.4 m/s² (0.65g) |
| Brake/accel ratio | 0.45 | 0.45 |
| Peak speed (10.5m) | 17.4 m/s | 10.0 m/s |
| Race time (to finish) | ~1.0 s | ~1.7 s |

**The fan is worth ~0.7 s.** This is an enormous advantage.

## Race Timeline (Ideal Run)

Fan is pre-spun to 100% before the start signal — full downforce from time zero.

```
Time   Distance   Speed    Phase          Fan    Control Action
─────  ─────────  ───────  ─────────────  ─────  ──────────────────
-30s   0.0 m      0 m/s   armed           100%  Fan at full, calibrate EKF
-1.0s  0.0 m      0 m/s   wait_for_start  100%  Full downforce, ready
 0.0s  0.0 m      0 m/s   LAUNCH          100%  Light detected! Max current
 0.1s  0.2 m      4.6 m/s traction_accel  100%  Full traction from start
 0.2s  0.9 m      9.2 m/s traction_accel  100%  Accelerating at ~46 m/s²
 0.3s  2.0 m      13.8m/s traction_accel  100%  Approaching peak speed
 0.38s 3.3 m      17.4m/s BRAKING         100%  d_switch reached! Reverse torque
 0.5s  4.7 m      14.9m/s braking         100%  Decelerating, fan holds grip
 0.7s  7.3 m      10.7m/s braking         100%  Still decelerating
 0.9s  9.5 m      5.7 m/s finish_approach 100%  Almost at finish line
 0.99s 10.0 m     4.6 m/s FINISH CROSS    100%  Finish line crossed!
 1.1s  10.3 m     1.9 m/s braking         100%  Final approach to stop
 1.2s  10.5 m     0.0 m/s STOPPED         →0%   +1 point bonus!
```

## Controller Interaction Map

```
              ┌───────────────────┐
              │ Race State Machine │
              │ (sequence control) │
              └─────┬─────────────┘
                    │ phase transitions
         ┌──────────┼──────────┐
         ▼          ▼          ▼
   ┌──────────┐ ┌────────┐ ┌──────┐
   │Longitudi-│ │  Yaw   │ │ Fan  │
   │nal Ctrl  │ │  Ctrl  │ │ Ctrl │
   └────┬─────┘ └───┬────┘ └──┬───┘
        │ I_cmd     │ ΔI       │ PWM
        ▼           ▼          ▼
   ┌──────────────────────┐ ┌──────┐
   │ I_L = I_cmd + ΔI     │ │ Fan  │
   │ I_R = I_cmd - ΔI     │ │ ESC  │
   │     ↓ slip limiter    │ └──────┘
   │ I_L = clamp(I_L)     │
   │ I_R = clamp(I_R)     │
   └──────────┬───────────┘
              │
        ┌─────┴─────┐
        ▼           ▼
   ┌─────────┐ ┌─────────┐
   │ VESC L  │ │ VESC R  │
   │ (master)│ │ (CAN)   │
   └─────────┘ └─────────┘
```

## What Needs to Happen Before Testing

### Must measure:
1. **Wheel diameter** → sets speed calculation, slip ratio
2. **Car mass** → sets force calculations
3. **CG position** (longitudinal + height) → weight transfer
4. **Wheelbase** → weight transfer denominator

### Must implement (firmware):
1. BMI088 driver (replace BNO055)
2. VESC UART driver
3. EKF (Core 0)
4. Fan PWM control
5. Photodiode ADC + interrupt for start detect
6. Race state machine
7. Longitudinal controller
8. Yaw controller
9. Logging (RAM buffer)

### Must calibrate:
1. μ on actual lona PVC surface
2. Fan downforce vs RPM (ideally on a scale)
3. Fan spin-up curve under load
4. VESC current → actual torque relationship
5. EKF noise parameters (Q, R)
6. Controller gains (K_p, K_i, K_slip, etc.)
7. d_switch on actual track length

## Page Map

### Physics & Models
- [[tire-friction-model]] — F = μ·N, traction force from first principles
- [[weight-transfer-analysis]] — why braking < acceleration, sensitivity analysis
- [[speed-profile-calculator]] — optimal bang-bang trajectory with real numbers

### Controllers
- [[longitudinal-controller]] — feedforward + PI + slip limiter, VESC commands
- [[yaw-controller]] — PD on yaw rate, differential torque
- [[braking-controller]] — braking trigger, ABS logic, stop detection
- [[fan-ramp-strategy]] — fan schedule across race phases

### State Estimation
- [[ekf-state-estimator]] — concept overview
- [[ekf-design-detail]] — state vector, equations, adaptive-R, implementation code

### Infrastructure
- [[vesc-communication]] — UART protocol, CAN forwarding, telemetry fields
- [[software-architecture]] — dual-core split, state machine states

### Reference
- [[bang-bang-control]] — theoretical justification
- [[mpcc-reference]] — overkill alternative, tire model concepts

## Related Pages

- [[overview]] — project context
- [[recommended-control-architecture]] — the recommended approach (per-wheel slip PI + yaw PD + adaptive d_switch)
- [[control-strategy]] — original high-level page (this deep dive supersedes it)
- [[car-specification]] — hardware this all runs on
