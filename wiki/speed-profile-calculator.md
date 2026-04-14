---
title: Speed Profile Calculator
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", assets]
tags: [trajectory, speed-profile, bang-bang, optimization, core-research]
---

# Speed Profile Calculator

The precomputed velocity-vs-distance profile that the car follows during a race. This is the "calculator" Tra la dier asked for — the core planning component.

## Problem Statement

Given:
- Track length: D_track ≈ 10 m (to finish line)
- Stop target: D_stop = D_track + 0.5 m = 10.5 m (for +1 point bonus)
- Max acceleration: a_max (traction-limited, from [[tire-friction-model]])
- Max braking: a_brake (traction-limited, from [[weight-transfer-analysis]])
- Start from rest: v(0) = 0
- End at rest: v(D_stop) = 0

Find: the velocity profile v(d) that **minimizes time** to cross D_track.

## Solution: Bang-Bang Profile

Since both acceleration and braking are bounded, and we want minimum time, the optimal solution is [[bang-bang-control]]:

1. **Phase 1 — Full acceleration** from d=0 to d=d_switch
2. **Phase 2 — Full braking** from d=d_switch to d=D_stop

There is no coasting phase in the optimal solution.

### Peak velocity

At the switching point, the car reaches peak velocity v_peak. From kinematics:

**Acceleration phase**: `v_peak² = 2 · a_max · d_switch`
**Braking phase**: `v_peak² = 2 · a_brake · (D_stop - d_switch)`

Setting equal:
```
2 · a_max · d_switch = 2 · a_brake · (D_stop - d_switch)
d_switch = D_stop · a_brake / (a_max + a_brake)
```

And:
```
v_peak = sqrt(2 · D_stop · a_max · a_brake / (a_max + a_brake))
```

### Time computation

```
t_accel = v_peak / a_max
t_brake = v_peak / a_brake
t_total = t_accel + t_brake = v_peak · (1/a_max + 1/a_brake)
```

### Time to cross finish line

The finish line is at D_track, not D_stop. If d_switch < D_track (car is still accelerating at finish):
```
v_finish = sqrt(2 · a_max · D_track)      (if D_track ≤ d_switch)
t_finish = sqrt(2 · D_track / a_max)
```

If d_switch > D_track... that can't happen with D_track=10m and D_stop=10.5m unless braking is extremely weak.

Actually, let's check: d_switch = D_stop · a_brake/(a_max + a_brake). If a_brake < a_max (which it is), then d_switch < D_stop/2. With D_stop=10.5m, d_switch is well under 5m. So the car is already braking when it crosses the finish at 10m. Need to compute finish crossing time during the braking phase.

```
d_finish_in_brake = D_track - d_switch
v_finish² = v_peak² - 2·a_brake·d_finish_in_brake
t_finish = t_accel + (v_peak - v_finish)/a_brake
```

## Numerical Example (placeholder values)

Using estimates from [[tire-friction-model]]:
- a_max = 46.1 m/s² (with fan at full — optimistic)
- a_brake = 21.0 m/s²
- D_stop = 10.5 m
- D_track = 10.0 m

**Switching point:**
```
d_switch = 10.5 · 21.0 / (46.1 + 21.0) = 220.5 / 67.1 = 3.29 m
```

**Peak velocity:**
```
v_peak = sqrt(2 · 10.5 · 46.1 · 21.0 / 67.1) = sqrt(302.8) = 17.4 m/s  (62.6 km/h)
```

**Race time breakdown:**
```
t_accel = 17.4 / 46.1 = 0.377 s
t_brake = 17.4 / 21.0 = 0.829 s
t_total = 1.206 s (to full stop at 10.5 m)
```

**Finish line crossing:**
```
d_in_brake = 10.0 - 3.29 = 6.71 m
v_finish² = 17.4² - 2·21.0·6.71 = 302.8 - 281.8 = 21.0
v_finish = 4.58 m/s (16.5 km/h)
t_finish = 0.377 + (17.4 - 4.58)/21.0 = 0.377 + 0.610 = 0.987 s
```

**Summary:**
| Metric | Value |
|---|---|
| Switching point | 3.29 m (31% of total distance) |
| Peak speed | 17.4 m/s (62.6 km/h) |
| Speed at finish | 4.58 m/s (16.5 km/h) |
| Time to finish | 0.987 s |
| Time to full stop | 1.206 s |
| Acceleration phase | 0.377 s, 3.29 m |
| Braking phase | 0.829 s, 7.21 m |

## The Profile as a Function of Distance

For real-time tracking, the controller needs v_target(d):

```
if d ≤ d_switch:
    v_target(d) = sqrt(2 · a_max · d)
else:
    v_target(d) = sqrt(2 · a_brake · (D_stop - d))
```

And the corresponding acceleration command:
```
if d ≤ d_switch:
    a_target = a_max
else:
    a_target = -a_brake
```

## Reality Corrections

The ideal profile above assumes constant a_max and a_brake. Reality is messier:

### 1. ~~Fan spin-up delay~~ — Eliminated
The fan is pre-spun to 100% before the start signal (see [[fan-ramp-strategy]]). Full downforce is available from the moment of launch, so **a_max is constant from time zero**. This makes the ideal bang-bang calculation directly applicable.

### 2. Motor torque vs speed
At low speed, the VESC can deliver maximum current (and torque). As speed increases, back-EMF reduces available current. If the motor hits its voltage ceiling before the traction limit, a_max drops.

With 520KV on 6S (22.2V): max RPM ≈ 11,544
Max wheel speed: v_max = π · 0.0525 · 11544/60 ≈ 31.8 m/s

Since v_peak ≈ 17.4 m/s < 31.8 m/s, the motor shouldn't hit the voltage limit. **Traction is the binding constraint, not motor capability.** This is good — it means the VESC current limit is the primary control knob.

### 3. Odometry uncertainty
The braking point is triggered by distance. If odometry has ±X cm error, the car might:
- Brake too late → overshoot the 0.5 m stop zone
- Brake too early → slower finish time

**Safety margin**: brake slightly early. The time cost of 10 cm extra braking distance is small; the penalty for overshooting is total loss of the stop bonus.

### 4. Time-varying traction
Traction changes during the run due to:
- Fan RPM ramping up
- Tire temperature
- Surface irregularities

The precomputed profile should use **conservative** a_max and a_brake values. The real-time controller can be more aggressive if slip margin is good.

## ~~Profile with Fan Ramp-Up~~ — No Longer Needed

Since the fan is pre-spun to 100% before the start (see [[fan-ramp-strategy]]), there is no ramp-up phase. The simple two-phase bang-bang profile (constant a_max then constant a_brake) is directly valid. No sub-phases needed.

## Implementation

The speed profile is **precomputed before the race** (during `armed` state) based on calibrated parameters. During the race, the [[longitudinal-controller]] tracks this profile using VESC current commands and EKF state feedback.

```c
// Pseudocode for profile lookup
float target_speed(float distance) {
    if (distance <= d_switch)
        return sqrtf(2.0f * a_max * distance);
    else
        return sqrtf(2.0f * a_brake * (d_stop - distance));
}
```

## Related Pages

- [[tire-friction-model]] — provides a_max and a_brake
- [[weight-transfer-analysis]] — explains why a_brake << a_max
- [[bang-bang-control]] — theoretical justification
- [[longitudinal-controller]] — tracks this profile in real time
- [[fan-ramp-strategy]] — how fan spin-up affects the profile
- [[control-strategy]] — overall architecture
