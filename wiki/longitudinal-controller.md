---
title: Longitudinal Controller
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets]
tags: [controller, longitudinal, torque, vesc, core-research]
---

# Longitudinal Controller

The real-time controller that tracks the precomputed [[speed-profile-calculator|speed profile]] by commanding motor current through the VESCs.

## Control Loop

```
                    ┌─────────────────┐
  v_target(d) ──→  │  Speed Profile   │
                    │  Lookup          │
                    └───────┬─────────┘
                            │ v_target, a_target
                            ▼
                    ┌─────────────────┐
  v_estimate ──→   │  Longitudinal    │──→ I_cmd (current command)
  a_estimate ──→   │  Controller      │──→ to VESCs via UART
  λ_slip     ──→   │                  │
                    └─────────────────┘
                            ▲
                    ┌───────┴─────────┐
                    │  EKF State       │
                    │  Estimator       │
                    └─────────────────┘
```

## Control Strategy: Feedforward + Feedback + Slip Limiter

### Layer 1 — Feedforward

The speed profile gives us the desired acceleration at each distance. Convert to current:

```
I_ff = a_target · m · r / K_t
```

Where:
- `a_target` = +a_max (accelerating) or -a_brake (braking)
- `m` = car mass
- `r` = wheel radius
- `K_t` = motor torque constant = 60 / (2π · KV) = 60 / (2π · 520) ≈ 0.0184 N·m/A

This is approximate (ignores drivetrain losses, rolling resistance) but gives the VESC a reasonable starting point.

### Layer 2 — Feedback (PI on speed error)

Correct for model errors and disturbances:

```
e_v = v_target - v_estimate
I_fb = K_p · e_v + K_i · ∫e_v dt
```

Total current command:
```
I_cmd = I_ff + I_fb
```

**Integral anti-windup**: clamp the integrator when I_cmd is saturated (at slip limit or VESC max current).

### Layer 3 — Slip Limiter (overrides everything)

If the [[ekf-state-estimator]] reports slip above threshold:

```
if |λ| > λ_threshold:
    I_cmd = I_cmd · (1 - K_slip · (|λ| - λ_threshold))
    I_cmd = max(I_cmd, I_min)  // don't reverse polarity
```

This is a proportional slip reduction. More aggressive slip → stronger current reduction.

Alternative: hard limit approach
```
if |λ| > λ_limit:
    I_cmd = I_hold  // fixed low current until grip returns
```

The proportional approach is smoother but needs tuning. The hard limit is simpler and more conservative.

## VESC Command Interface

The Pico communicates with the master VESC via UART (GPIO4/5). The master forwards to the second VESC over CAN.

### Command options in VESC firmware:

| Command | What it does | Suitability |
|---|---|---|
| `COMM_SET_CURRENT` | Set motor current directly (A) | **Best for traction control** — direct torque control |
| `COMM_SET_DUTY` | Set duty cycle (0–1) | Open-loop, no torque control |
| `COMM_SET_RPM` | Set target RPM | VESC PID controls speed — conflicts with our controller |
| `COMM_SET_CURRENT_BRAKE` | Set braking current | **Best for braking phase** |

**Recommended**: Use `COMM_SET_CURRENT` for acceleration and `COMM_SET_CURRENT_BRAKE` for braking. This gives direct control over motor torque, which maps cleanly to traction force.

### Differential drive

Both motors get approximately the same current command from the longitudinal controller. The [[yaw-controller]] adds a small differential:

```
I_left  = I_cmd + ΔI_yaw
I_right = I_cmd - ΔI_yaw
```

## State Machine Integration

| Race State | Longitudinal Action |
|---|---|
| `wait_for_start` | I_cmd = 0, fan at pre-spin |
| `launch` | Full current up to slip limit, aggressive feedforward |
| `traction_limited_accel` | Track speed profile, slip limiter active |
| `finish_approach` | Switch to braking at d_switch |
| `brake_to_stop` | COMM_SET_CURRENT_BRAKE, slip limiter for lockup prevention |
| `post_run` | I_cmd = 0, disable motors |

## Launch Control

Since the fan is pre-spun to 100% before the start signal (see [[fan-ramp-strategy]]), full traction is available from time zero. Launch is straightforward:

1. **Pre-start**: fan at 100%, VESC armed, EKF calibrated
2. **Light detected** (photodiode interrupt): immediately command full launch current (I_max_accel)
3. **Slip limiter active**: if traction is slightly less than modeled, the limiter catches it
4. **Normal profile tracking** from the first control step — no special ramp needed

```c
// Launch is just the normal controller with d ≈ 0
float launch_current = I_max_accel;  // full traction available immediately
```

## Braking — Special Case

Braking is the most dangerous phase — if rear wheels lock, the car will skid unpredictably.

1. **Trigger**: distance from EKF exceeds d_switch
2. **Command**: switch to `COMM_SET_CURRENT_BRAKE` with brake current limit
3. **Slip monitoring**: watch λ < 0 (wheels slower than car). If lockup detected:
   - Reduce brake current immediately
   - Brief release + reapply (ABS-like behavior)
4. **Stop detection**: when |v| < v_stopped_threshold for T_confirm ms → transition to post_run

## Tuning Parameters

| Parameter | Description | Starting Point |
|---|---|---|
| K_p | Speed error proportional gain | ~5.0 A/(m/s) |
| K_i | Speed error integral gain | ~1.0 A/(m/s·s) |
| K_slip | Slip reduction gain | ~10.0 |
| λ_threshold | Slip detection threshold | 0.08 |
| I_max_accel | Max acceleration current | experimentally determined |
| I_max_brake | Max braking current | experimentally determined |
| d_switch | Distance to start braking | from speed profile calculator |
| v_stopped | Speed below which car is "stopped" | 0.05 m/s |

## Update Rate

The longitudinal controller runs on **Core 1** at the control loop rate. Target: **1 kHz** (1 ms loop). This is achievable on Pico 2 W and provides fast slip reaction.

VESC UART update rate is typically 50–200 Hz — the controller can run faster internally and send VESC commands at the UART rate.

## Related Pages

- [[speed-profile-calculator]] — the profile being tracked
- [[ekf-state-estimator]] — provides v, d, a, λ estimates
- [[yaw-controller]] — provides ΔI_yaw differential
- [[traction-control]] — slip detection and management
- [[braking-controller]] — detailed braking logic
- [[vesc-communication]] — UART protocol details
- [[software-architecture]] — Core 1 responsibilities
