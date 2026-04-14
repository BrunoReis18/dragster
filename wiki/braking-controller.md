---
title: Braking Controller
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets]
tags: [braking, controller, stopping, core-research]
---

# Braking Controller

The most consequence-heavy part of control. Get it wrong and you either:
- Overshoot → lose the +1 stop bonus (or the +0.5 if really bad)
- Undershoot → lose time with unnecessary braking distance
- Lock wheels → lose lateral stability → possible lane departure → 0 points

## Braking Trigger

Triggered by **distance from EKF** exceeding the precomputed switching point:

```
if d_estimate ≥ d_switch:
    transition to BRAKE
```

Where `d_switch` is from [[speed-profile-calculator]].

### Safety margin on d_switch

Because odometry has uncertainty, use a **conservative d_switch**:

```
d_switch_safe = d_switch - d_margin
```

Where `d_margin` accounts for:
- Odometry error (±ε_d)
- Controller reaction time (Δt · v_peak → distance traveled during transition)
- Wheel slip transient during brake onset

Suggested: `d_margin = 0.05–0.15 m` (5–15 cm). This costs < 10 ms of race time but significantly improves stop reliability.

## Braking Algorithm

### Phase 1: Brake onset (0–50 ms)
- Command `COMM_SET_CURRENT_BRAKE` with initial brake current I_brake_initial
- Don't go to max immediately — ramp up over ~20-50 ms to avoid shock-loading the tires
- Monitor slip ratio from EKF

### Phase 2: Steady braking
- Track the braking speed profile: `v_target(d) = sqrt(2 · a_brake · (D_stop - d))`
- PI feedback on speed error, same structure as [[longitudinal-controller]]
- Slip limiter active — if wheels approach lockup, reduce brake current

### Phase 3: Final approach (v < 1 m/s)
- Reduce brake current — traction available is lower at near-zero speed (less weight transfer benefit)
- At very low speed, odometry resolution degrades — rely more on IMU deceleration measurement
- Switch to "hold" mode: minimal brake current just to prevent rolling

### Phase 4: Stop detection
```
if |v_estimate| < v_stopped (0.05 m/s) for T_confirm (50–100 ms):
    → transition to POST_RUN
    → set I_cmd = 0
    → log final position
```

## Anti-Lock Braking (ABS)

Rear wheels only — no front brakes. If rear wheels lock:
1. Car slides on locked tires (lower friction than rolling)
2. No lateral stability — car can spin
3. Stopping distance increases

### Simple ABS algorithm:

```
if λ < -λ_lock_threshold:      // wheels decelerating too fast
    I_brake = I_brake * RELEASE_FACTOR   // reduce to 30-50%
    state = ABS_RELEASE
    
if state == ABS_RELEASE and |λ| < λ_recover_threshold:
    I_brake = I_brake_target   // reapply full braking
    state = ABS_APPLY
```

Cycle time: ~10-20 ms per cycle at 1 kHz control rate.

### Do we actually need ABS?

Maybe not, if:
- The brake current limit is set conservatively below lockup threshold
- The surface is consistent (no surprise low-friction patches)
- The EKF slip estimate is reliable enough for the simple slip limiter

Start without ABS. Add it if lockup is observed during testing.

## Fan During Braking

The fan should be at **maximum RPM** during braking:
- More downforce → more normal force → more braking grip
- The fan was ramping up during the acceleration phase, so it should be near peak by braking time
- Keep fan running through stop — it helps the final low-speed braking too

See [[fan-ramp-strategy]] for the full schedule.

## Stopping Precision Analysis

Target: stop within 0.5 m after finish line (10.0–10.5 m from start)

Sources of error:

| Source | Magnitude | Mitigation |
|---|---|---|
| Odometry drift over 10 m | ±50–100 mm | Calibrate wheel diameter, use EKF |
| EKF latency | 1–5 ms → 5–85 mm at speed | Predict-ahead in profile lookup |
| Brake onset transient | 20–50 ms → variable | Include in d_margin |
| Surface friction variation | unpredictable | Conservative brake current |
| Tire temperature variation | slow, run-to-run | Recalibrate between rounds |

**Total budget**: ±100–200 mm of uncertainty. With a 500 mm window, there's margin if the braking trigger is set conservatively.

## Calibration on Race Day

```
1. Measure actual track length (may not be exactly 10.000 m)
2. Run calibration laps:
   a. Low-speed brake tests → measure actual a_brake
   b. Medium-speed tests → validate braking distance model
   c. Full-speed test → validate stop precision
3. Adjust d_switch and d_margin based on results
4. Store calibrated values in config (DIP switches can select presets)
```

## Related Pages

- [[speed-profile-calculator]] — provides d_switch and braking profile
- [[longitudinal-controller]] — shares the VESC command interface
- [[weight-transfer-analysis]] — explains why braking grip is limited
- [[tire-friction-model]] — braking force limits
- [[ekf-state-estimator]] — provides d, v, λ for braking decisions
- [[fan-ramp-strategy]] — fan at max during braking
- [[competition-rules]] — stop bonus scoring
