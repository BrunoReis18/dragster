---
title: EKF Design Detail
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets]
tags: [ekf, state-estimation, kalman, imu, core-research]
---

# EKF Design Detail

Detailed design for the [[ekf-state-estimator]] — state vector, process model, measurement models, and adaptive noise.

## State Vector

Minimal state vector for the dragster:

```
x = [d, v, ψ, b_a, b_g]ᵀ
```

| State | Symbol | Description | Units |
|---|---|---|---|
| Distance | d | Accumulated distance along track | m |
| Speed | v | Longitudinal velocity | m/s |
| Heading | ψ | Yaw angle relative to track | rad |
| Accel bias | b_a | BMI088 accelerometer x-axis bias | m/s² |
| Gyro bias | b_g | BMI088 gyroscope z-axis bias | rad/s |

**Why include biases?** The BMI088 has non-zero bias that drifts with temperature. Over a 1 s race, even a small accel bias (0.05 m/s²) accumulates 25 mm of position error. Estimating it in the EKF removes it.

**Why not lateral position?** Lateral position (y) is useful for the [[yaw-controller]] but hard to estimate accurately from IMU alone. It can be derived from `y ≈ d · sin(ψ)` for small ψ, which is computed outside the EKF.

## Process Model (Prediction Step)

Runs on every IMU sample (Core 0). Using IMU measurements as inputs (not states):

```
d(k+1) = d(k) + v(k)·dt
v(k+1) = v(k) + (a_imu_x - b_a)·dt
ψ(k+1) = ψ(k) + (ω_imu_z - b_g)·dt
b_a(k+1) = b_a(k)          // random walk
b_g(k+1) = b_g(k)          // random walk
```

Where:
- `a_imu_x` = BMI088 accelerometer reading (longitudinal axis)
- `ω_imu_z` = BMI088 gyroscope reading (yaw axis)
- `dt` = IMU sample period

### Jacobian F (for covariance propagation)

```
F = ∂f/∂x = | 1  dt  0   0    0  |
             | 0  1   0  -dt   0  |
             | 0  0   1   0   -dt |
             | 0  0   0   1    0  |
             | 0  0   0   0    1  |
```

### Process noise Q

```
Q = diag([q_d, q_v, q_ψ, q_ba, q_bg]) · dt
```

Where:
- `q_d` ≈ 0.001 m² — position process noise (small, driven by velocity)
- `q_v` ≈ 1.0 m²/s² — velocity noise (IMU accel noise squared)
- `q_ψ` ≈ 0.001 rad² — heading noise (gyro noise squared)
- `q_ba` ≈ 0.0001 — accel bias random walk
- `q_bg` ≈ 0.00001 — gyro bias random walk

These need tuning. Start with BMI088 datasheet noise specs and adjust empirically.

## Measurement Model — Wheel Odometry (Update Step)

Runs when VESC data arrives (typically 50–200 Hz).

**Measurement**: average wheel speed from both VESCs

```
v_wheels = (v_left + v_right) / 2 = r · (ω_left + ω_right) / 2
```

**Measurement model**:
```
z_odo = v_wheels
h(x) = v      (just the velocity state)
H = [0, 1, 0, 0, 0]
```

**Measurement noise R_odo**: this is the key to adaptive behavior.

### Adaptive R for Slip Detection

When wheels are gripping, odometry is accurate → low R.
When wheels are slipping, odometry is unreliable → high R.

```
λ = (r·ω_avg - v_estimate) / max(|v_estimate|, 0.1)

if |λ| < λ_threshold:
    R_odo = R_base              // e.g., 0.01 (m/s)²
else:
    R_odo = R_base + R_slip · |λ|²   // ramp up with slip severity
```

Effect: during slip, the EKF ignores wheel speed and propagates with IMU only. When grip returns, odometry pulls the estimate back.

**This is the most important design decision in the EKF.** It's what makes slip detection work — the EKF's speed estimate tracks the actual car speed (from IMU integration), not the spinning wheel speed. The slip ratio λ then compares these two sources.

## Measurement Model — Distance (Optional)

If the VESC also reports accumulated tachometer counts, a second measurement:

```
z_dist = accumulated_distance_from_vesc
h(x) = d
H = [1, 0, 0, 0, 0]
```

With the same adaptive R approach — trust it when not slipping, ignore during slip.

## IMU Calibration (Before Launch)

During `armed` and `wait_for_start`, the car is stationary. Use this time:

```
// Collect N samples (e.g., N=500 at 1 kHz = 0.5 s)
b_a_init = mean(a_imu_x[0:N])  // should be ~0 if car is level
b_g_init = mean(ω_imu_z[0:N])  // gyro bias at current temperature

// Initialize EKF state
x = [0, 0, 0, b_a_init, b_g_init]ᵀ
P = diag([0.001, 0.01, 0.001, 0.1, 0.01])  // initial covariance
```

Also check: if `|a_imu_x - b_a_init| > threshold` during calibration, the car is moving → abort, recalibrate.

## Numerical Stability

For a 1 kHz EKF on a Pico 2 W:
- State is 5-dimensional → covariance P is 5×5 = 25 floats
- Prediction: ~50 float multiplications → trivial at 150 MHz
- Update: one matrix inversion (scalar since H is a single row) → trivial
- **Use single-precision float32** — sufficient for a 1 s race
- Total EKF computation: < 10 μs per step → well within 1 ms budget

## Implementation Sketch

```c
typedef struct {
    float x[5];        // state vector
    float P[5][5];     // covariance
    float Q[5];        // process noise diagonal
    float R_base;      // base odometry noise
    float R_slip;      // slip noise multiplier
    float lambda_thresh; // slip threshold
} EKF;

void ekf_predict(EKF* ekf, float a_imu, float w_imu, float dt) {
    float ba = ekf->x[3];
    float bg = ekf->x[4];
    
    // State prediction
    ekf->x[0] += ekf->x[1] * dt;           // d
    ekf->x[1] += (a_imu - ba) * dt;         // v
    ekf->x[2] += (w_imu - bg) * dt;         // ψ
    // b_a, b_g unchanged
    
    // Covariance prediction (simplified — diagonal dominant)
    ekf->P[0][0] += 2*ekf->P[0][1]*dt + ekf->P[1][1]*dt*dt + ekf->Q[0]*dt;
    ekf->P[1][1] += ekf->Q[1] * dt;
    ekf->P[2][2] += ekf->Q[2] * dt;
    ekf->P[3][3] += ekf->Q[3] * dt;
    ekf->P[4][4] += ekf->Q[4] * dt;
    // cross-terms update omitted for brevity — implement full 5x5
}

void ekf_update_odometry(EKF* ekf, float v_wheels) {
    float v_est = ekf->x[1];
    float slip = (v_wheels - v_est) / fmaxf(fabsf(v_est), 0.1f);
    
    // Adaptive R
    float R;
    if (fabsf(slip) < ekf->lambda_thresh)
        R = ekf->R_base;
    else
        R = ekf->R_base + ekf->R_slip * slip * slip;
    
    // Kalman gain (scalar since H = [0,1,0,0,0])
    float S = ekf->P[1][1] + R;
    float K[5];
    for (int i = 0; i < 5; i++)
        K[i] = ekf->P[i][1] / S;
    
    // Innovation
    float y = v_wheels - v_est;
    
    // State update
    for (int i = 0; i < 5; i++)
        ekf->x[i] += K[i] * y;
    
    // Covariance update (Joseph form for stability)
    // P = (I - K·H) · P · (I - K·H)ᵀ + K·R·Kᵀ
    // Simplified for single measurement:
    for (int i = 0; i < 5; i++)
        for (int j = 0; j < 5; j++)
            ekf->P[i][j] -= K[i] * ekf->P[1][j];
}
```

## Related Pages

- [[ekf-state-estimator]] — high-level concept page
- [[longitudinal-controller]] — consumes v, d, λ
- [[yaw-controller]] — consumes ψ, ω_z
- [[traction-control]] — slip estimate from adaptive-R
- [[software-architecture]] — Core 0 placement
