---
title: Recommended Control Architecture
type: analysis
created: 2026-04-07
updated: 2026-04-07
sources:
  - CAR_SPEC.md
  - Group Chat That's All Fun & Games.md
  - assets
tags:
  - control
  - architecture
  - slip
  - traction
  - vesc
  - recommendation
  - core-research
---
0
# Recommended Control Architecture

This page describes the recommended control system for the dragster, from the ground up. It's written to be self-contained — you should be able to understand the full approach by reading just this page. Links to detailed wiki pages are provided where you want to go deeper.

---

## Part 1: What Problem Are We Solving?

The race is simple: start from rest, go 10 meters as fast as possible, stop within 0.5 m of the finish line, stay inside a 30 cm lane. The whole thing takes about 1 second.

The **hard part** isn't deciding what to do — it's obvious: floor it, then brake. The hard part is **getting the most out of the tires**. The motors have far more torque than the tires can handle. If you just send maximum current, the wheels spin uselessly (like a car on ice revving its engine). If you're too conservative, you leave performance on the table.

So the core challenge is: **command as much torque as the tires can transmit to the ground, and not one newton more.**

This is called **traction control**, and it's where races are won or lost.

---

## Part 2: The Key Concept — Slip Ratio

To understand traction control, you need to understand one number: the **slip ratio** (λ, lambda).

### What is slip ratio?

When a tire accelerates a car, the tire surface moves slightly faster than the car itself. Think of it like walking on sand — your foot pushes back, and it slides a little before the sand pushes you forward. That small amount of sliding is called **slip**.

The slip ratio measures how much faster the tire surface is moving compared to the car:

```
λ = (tire surface speed - car speed) / car speed

where tire surface speed = wheel radius × wheel angular velocity
                         = r × ω
```

Some examples:
- **λ = 0**: wheel and car at exactly the same speed. No force being transmitted — the tire is just rolling freely
- **λ = 0.08**: tire surface is 8% faster than the car. This is a small, controlled amount of slip. The tire is gripping well and pushing the car forward efficiently
- **λ = 0.30**: tire surface is 30% faster. The wheel is spinning too fast — like a burnout. Grip is actually *worse* than at λ = 0.08
- **λ = 1.0**: wheel spinning on a stationary car. Zero useful traction

### The grip curve

Here's the crucial insight: **grip is not proportional to slip**. There's a peak:

```
Grip force
    │
    │         ╭──╮ ← PEAK GRIP (λ ≈ 0.08)
    │        ╱    ╲
    │       ╱      ╲───────── sliding (less grip!)
    │      ╱
    │     ╱
    │    ╱
    │   ╱
    │  ╱
    └──┼──────┼──────────────── Slip ratio (λ)
       0    0.08          0.30
```

At low slip (λ < 0.08), more slip = more grip. The tire is in its elastic range — the rubber deforms and springs back, generating force.

At the peak (λ ≈ 0.08), grip is maximized. This is the sweet spot.

Past the peak (λ > 0.08), the tire starts truly sliding. Grip drops. The rubber is skidding over the surface rather than gripping it. This is what happens when wheels "spin" — they're past the peak and losing traction.

**The goal: hold each tire at the peak of this curve throughout the entire race.**

The exact peak location (0.08 is an estimate) depends on the tire compound (20A polyurethane) and surface (lona PVC). It must be measured on the actual track. See [[tire-friction-model]] for the underlying physics.

### Braking slip

During braking, the same concept applies but in reverse. The wheels turn slower than the car:

```
λ_brake = (r·ω - v) / v     → negative number (wheel slower than car)
```

- **λ = -0.06**: wheel is 6% slower than the car. Good braking grip.
- **λ = -1.0**: wheel completely locked (not turning). This is what ABS prevents — a locked wheel has less grip than a slightly slipping one, and you lose directional stability.

The braking peak is at a slightly lower magnitude (|λ| ≈ 0.06 vs 0.08 for acceleration) because during braking, weight transfers forward and off the rear wheels (see [[weight-transfer-analysis]]), which makes the rear tires more fragile.

---

## Part 3: The Key Insight — Let the VESC Do the Hard Work

The VESC A50S motor controller has a built-in **speed control mode**. When you send it `COMM_SET_RPM`, the VESC's internal PID controller adjusts motor current to maintain the target RPM. This internal loop runs at **20-30 kHz** — about 20-30 times faster than anything we could do from the Pico.

Here's the insight: **if we know the car's speed and the optimal slip ratio, we know exactly how fast we want each wheel to spin.** We just tell each VESC the target RPM, and it handles the torque modulation internally.

```
target_wheel_speed = car_speed × (1 + λ*)

If the car is going 10 m/s and λ* = 0.08:
    target_wheel_speed = 10 × 1.08 = 10.8 m/s at the tire surface
    target_RPM = 10.8 / wheel_radius × conversion to eRPM
```

The VESC's fast internal loop then does the traction control for us:
- If the wheel starts spinning too fast (grip dropped) → VESC reduces current to hold the target RPM
- If the wheel has headroom (grip is good) → VESC increases current up to the configured max

This is effectively the same as implementing our own slip PI controller, except the VESC does it 20x faster and we don't have to write the code. Our job reduces to: **compute the right target RPM every millisecond and send it.**

---

## Part 4: The Architecture — Three Layers

```
┌──────────────────────────────────────────────────────┐
│ Layer 3: State Machine (decides WHAT to do)           │
│ "Are we accelerating or braking?"                     │
│ Runs at: 100 Hz (every 10 ms)                         │
│ Output: mode (launch/brake) + λ* target               │
└──────────────────────┬───────────────────────────────┘
                       │ mode, λ*
                       ▼
┌──────────────────────────────────────────────────────┐
│ Layer 2: Yaw Controller (keeps car STRAIGHT)          │
│ "Spin left wheel a bit faster, right a bit slower"    │
│ Runs at: 1 kHz (every 1 ms)                           │
│ Output: per-wheel ΔRPM for yaw correction              │
└──────────────────────┬───────────────────────────────┘
                       │ ΔRPM_yaw
                       ▼
┌──────────────────────────────────────────────────────┐
│ Layer 1: Target RPM Computation (sends commands)      │
│ "Left wheel: 15,400 eRPM. Right wheel: 15,200 eRPM" │
│ Runs at: 1 kHz (every 1 ms)                           │
│ Output: COMM_SET_RPM to each VESC                      │
└──────────────────────┬───────────────────────────────┘
                       │ target_eRPM_left, target_eRPM_right
                       ▼
┌──────────────────────────────────────────────────────┐
│ VESC Internal PID (the actual traction controller)    │
│ Adjusts motor current to track target RPM             │
│ Runs at: 20-30 kHz (inside the VESC firmware)         │
│ Respects configured max current limit                  │
└──────────────────────────────────────────────────────┘
```

The beauty of this architecture: the VESC's fast internal loop does the hard work (torque modulation for traction), and our code just computes what RPM each wheel should target. Let's go through each layer.

---

## Part 5: Layer 1 — Target RPM Computation

This is where the slip control happens, but it's surprisingly simple because the VESC does the heavy lifting.

### The math

Every millisecond, we compute:

```
1. Get car speed from EKF:           v̂
2. Compute desired wheel surface speed:  v_wheel = v̂ × (1 + λ*)
3. Convert to angular velocity:       ω = v_wheel / wheel_radius
4. Convert to eRPM for VESC:          eRPM = ω × 60/(2π) × pole_pairs
```

During **acceleration** (λ* = +0.08):
```
v_wheel = v̂ × 1.08     (wheel 8% faster than car → peak traction)
```

During **braking** (λ* = -0.06):
```
v_wheel = v̂ × 0.94     (wheel 6% slower than car → peak braking grip)
```

### What happens inside the VESC

When you send `COMM_SET_RPM(15000)`:

1. The VESC reads the actual motor RPM from the AS5047P encoder
2. It computes the error: `rpm_error = 15000 - actual_rpm`
3. Its internal PID adjusts motor current to reduce this error
4. The current is clamped to the configured maximum (set in VESC Tool)

This happens at 20-30 kHz. If the wheel suddenly loses grip and spins up, the VESC sees the RPM overshoot and immediately reduces current — in ~0.05 ms, far faster than we could react from the Pico at 1 ms.

### Why this IS traction control

It might seem like we're just doing speed control. But look at what's actually happening:

- We command a wheel speed that's λ* above the car speed
- The VESC pushes current until the wheel reaches that speed
- If the tire can grip → the car accelerates → v̂ rises → we raise the target RPM → VESC pushes more current → more acceleration
- If the tire can't grip → the wheel tries to spin past the target → VESC reduces current → torque drops to what the tire can handle

The VESC's speed PID is automatically finding the maximum torque the tire can sustain at the target slip ratio. That's exactly what a slip controller does — we've just moved the inner loop into the VESC where it runs 20x faster.

### The low-speed problem

At standstill (v̂ = 0), the target RPM would be 0 × 1.08 = 0. The VESC would just hold the wheels still — not useful for launching.

**Solution:** below a minimum speed, command a fixed low RPM that gets the car rolling without spinning the wheels:

```
if v̂ < V_MIN (0.5 m/s):
    target_RPM = LAUNCH_RPM    (a conservative value, tuned on track)
else:
    target_RPM = v̂ × (1 + λ*) / wheel_radius × conversion
```

`LAUNCH_RPM` is tuned to be just enough to get the car moving. Once v̂ crosses 0.5 m/s (which happens in ~20-30 ms), the normal slip-based RPM calculation takes over.

### Per-wheel control

Each VESC gets its own target RPM. This means each wheel independently tracks its own slip target. If the left wheel has less grip, its VESC backs off current while the right VESC maintains full effort. This is the same per-wheel slip control that top Formula Student teams use — just implemented inside the VESC instead of externally.

### Implementation

```c
// Conversion constants (computed once at startup)
#define RPM_CONVERSION  (60.0f / (2.0f * M_PI) * MOTOR_POLE_PAIRS / WHEEL_R)
// This converts wheel surface speed (m/s) to eRPM

float compute_target_erpm(float v_hat, float lambda_star) {
    float v_safe = fmaxf(v_hat, V_MIN);
    float v_wheel = v_safe * (1.0f + lambda_star);
    return v_wheel * RPM_CONVERSION;
}
```

---

## Part 6: Layer 2 — Yaw Controller (Keeping Straight)

### Why the car drifts

The car has no steering wheel. It steers by making one motor spin faster than the other (like a tank). Any small asymmetry — slightly different motor power, uneven tire grip, a bump — makes the car yaw (rotate). At 17 m/s, a 1-degree heading error causes ~3 cm/s of sideways drift. The lane is only 30 cm wide.

### How it works

The BMI088 gyroscope measures yaw rate (ω_z) — how fast the car is rotating. The controller applies a **differential RPM offset** to drive ω_z to zero (= going straight):

```
ΔRPM_yaw = Kp_yaw × ω_z
```

- Car rotating left → ω_z positive → ΔRPM_yaw positive → left wheel target goes up, right goes down → pushes car back right
- Car going straight → ω_z ≈ 0 → ΔRPM_yaw ≈ 0 → equal speed

Applied to the per-wheel targets:

```
eRPM_left  = eRPM_base + ΔRPM_yaw
eRPM_right = eRPM_base - ΔRPM_yaw
```

### Why it's limited

The yaw controller must not create too much speed difference between the wheels:

```
|ΔRPM_yaw| ≤ 0.15 × eRPM_base     (cap at 15% of base RPM)
```

If the difference were too large, one wheel would be spinning much faster than the other. On a straight track with a well-aligned car, small corrections are all you need. The 15% cap keeps it gentle.

### How the VESC handles yaw + traction together

Each VESC independently tracks its own target RPM. If the yaw controller asks the left wheel to spin faster, the left VESC increases current to reach that target — but only up to the configured max current. If the tire can't handle it (grip limit), the wheel can't reach the target, and the VESC naturally saturates at the traction limit. No special interaction logic needed — the VESC's speed PID and current limit handle it.

See [[yaw-controller]] for the full design including a heading-hold extension using the EKF's ψ estimate.

---

## Part 7: Layer 3 — State Machine (The Decision Maker)

The state machine is the simplest layer. It makes one decision: **are we accelerating or braking?**

### States

```
ARMED → WAIT_FOR_START → LAUNCH → BRAKE → STOPPED
```

- **ARMED**: fan spins up to 100%, EKF calibrates IMU biases
- **WAIT_FOR_START**: everything ready, waiting for the light signal
- **LAUNCH**: light detected! Set λ* = +0.08 (acceleration slip target). VESC max current configured for traction limit.
- **BRAKE**: triggered by adaptive d_switch (see below). Set λ* = -0.06 (braking slip target).
- **STOPPED**: car is stationary, motors off, fan ramps down

### When to brake: adaptive d_switch

This is the only "planning" decision in the whole system. Every control cycle, compute:

```
distance_needed_to_stop = v² / (2 × a_brake_conservative)

if (current_distance + distance_needed_to_stop) ≥ D_stop:
    switch to BRAKE
```

In plain English: "given how fast I'm going right now, can I still stop in time? If the answer is 'barely,' start braking now."

`a_brake_conservative` is set below the actual braking capability (maybe 80%) to leave a safety margin. Better to brake slightly early and stop 20 cm short than to brake late and overshoot.

This adaptive check gives you the re-planning benefit of MPC (it reacts to the actual speed, not a precomputed plan) at essentially zero computational cost — one multiply and one comparison per cycle.

### The accel → brake transition

When the state machine switches from LAUNCH to BRAKE:

1. λ* flips from +0.08 to -0.06
2. The target RPM drops (wheel should now spin slower than the car)
3. The VESC sees target RPM is below actual RPM → applies regenerative braking current
4. The VESC's internal PID manages the braking torque to track the new lower target

This transition happens naturally through the RPM command — no need to switch between `COMM_SET_CURRENT` and `COMM_SET_CURRENT_BRAKE`. The VESC speed mode handles both directions.

**Important:** you can also configure the VESC's max braking current separately from max drive current, so you can set a more conservative braking limit (because weight transfer reduces rear grip during braking — see [[weight-transfer-analysis]]).

---

## Part 8: How It All Fits Together

Here's the complete flow, every millisecond during the race:

### Step 1: Read sensors
```
Read BMI088 IMU → acceleration, yaw rate (ω_z)
Read VESC telemetry → ω_left, ω_right (wheel speeds), current, voltage
```

### Step 2: EKF update (Core 0)
```
Fuse IMU + wheel speeds → estimate vehicle speed (v̂) and distance (d̂)
See [[ekf-state-estimator]] and [[ekf-design-detail]]
```

### Step 3: State machine decides mode (every 10 ms)
```
Check adaptive d_switch → stay in LAUNCH or switch to BRAKE
Set λ* accordingly (+0.08 or -0.06)
```

### Step 4: Compute base target RPM
```
v_wheel = v̂ × (1 + λ*)
eRPM_base = v_wheel × RPM_CONVERSION
```

### Step 5: Yaw controller computes correction
```
ΔRPM_yaw = Kp_yaw × ω_z
Clamp to ±15% of eRPM_base
```

### Step 6: Per-wheel targets
```
eRPM_left  = eRPM_base + ΔRPM_yaw
eRPM_right = eRPM_base - ΔRPM_yaw
```

### Step 7: Send to VESCs
```
COMM_SET_RPM(eRPM_left)  → master VESC via UART
COMM_SET_RPM(eRPM_right) → second VESC via CAN forward
```

### The complete code

```c
// Constants (computed once)
#define LAMBDA_ACCEL    0.08f
#define LAMBDA_BRAKE   -0.06f
#define V_MIN           0.5f      // m/s — below this, use fixed launch RPM
#define YAW_LIMIT_FRAC  0.15f     // max yaw correction as fraction of base RPM
#define RPM_CONV        (60.0f / (2.0f * M_PI) * MOTOR_POLE_PAIRS / WHEEL_R)

// State
float lambda_star = LAMBDA_ACCEL;
int race_state = WAIT_FOR_START;

// Called at 1 kHz on Core 1
void control_loop(EKF_State *ekf) {

    // ── State machine (every 10th call = 100 Hz) ──
    static int sm_count = 0;
    if (++sm_count >= 10) {
        sm_count = 0;

        if (race_state == LAUNCH) {
            float d_stop_needed = ekf->v * ekf->v / (2.0f * A_BRAKE_CONSERVATIVE);
            if (ekf->d + d_stop_needed >= D_STOP) {
                race_state = BRAKE;
                lambda_star = LAMBDA_BRAKE;
            }
        }
        if (race_state == BRAKE && ekf->v < 0.05f) {
            race_state = STOPPED;
        }
    }

    // ── Target RPM from slip ratio ──
    float eRPM_base;
    if (race_state == STOPPED) {
        eRPM_base = 0.0f;
    } else if (ekf->v < V_MIN) {
        // Low-speed launch: fixed RPM to get rolling
        eRPM_base = LAUNCH_ERPM;
    } else {
        float v_wheel = ekf->v * (1.0f + lambda_star);
        eRPM_base = v_wheel * RPM_CONV;
    }

    // ── Yaw correction ──
    float dRPM_yaw = KP_YAW * ekf->omega_z;
    float yaw_limit = YAW_LIMIT_FRAC * fabsf(eRPM_base);
    dRPM_yaw = clampf(dRPM_yaw, -yaw_limit, yaw_limit);

    // ── Per-wheel commands ──
    float eRPM_left  = eRPM_base + dRPM_yaw;
    float eRPM_right = eRPM_base - dRPM_yaw;

    // ── Send to VESCs ──
    vesc_set_rpm(eRPM_left);
    vesc_set_rpm_can(1, eRPM_right);
}
```

That's the entire control system. About **40 lines of C** in the main loop. The complexity lives inside the VESC's speed PID (which someone else already wrote and tested) and the EKF (which runs on Core 0).

---

## Part 9: VESC Configuration

The VESC needs to be configured properly in VESC Tool for this to work. These settings are critical:

### Speed PID gains

The VESC's internal speed PID has Kp, Ki, Kd gains. These determine how aggressively the VESC adjusts current to track the target RPM.

- **Kp too low**: wheel speed drifts away from target, slow traction response
- **Kp too high**: current oscillates, wheels judder
- **Ki**: eliminates steady-state RPM error. Keep low to avoid windup
- **Kd**: adds damping. Usually set to zero or very small

These are tuned on the track with the car on lona PVC surface.

### Current limits

Set in VESC Tool, these cap the maximum current the speed PID can command:

| Setting | What to set | Why |
|---|---|---|
| Motor max current | Traction-limited max (from [[tire-friction-model]]) | Prevents the speed PID from commanding more current than the tires can handle even if the RPM error is large |
| Motor max braking current | Lower than drive current (~60-70%) | Weight transfer reduces rear grip during braking — see [[weight-transfer-analysis]] |
| Battery max current | Per battery spec | Protects the LiPo |
| Absolute max current | Emergency hard limit | Hardware protection |

The max current settings act as a **hardware safety net**. Even if our RPM command is wrong, the VESC will never push more current than the configured limit. This is important — it means a software bug can't burn the tires or overheat the motor.

### Ramp rates

The VESC can limit how fast current ramps up or down. A moderate ramp rate smooths torque transitions and reduces mechanical shock on the drivetrain (direct drive with no gearbox means torque spikes go straight to the wheels).

---

## Part 10: How the Layers Handle Conflicts

### What if yaw correction pushes a wheel too fast?

The yaw controller adds RPM to one wheel. If that wheel can't reach the target RPM because the tire is at its grip limit, the VESC pushes current up to the configured max and stops there. The wheel settles at whatever RPM the tire can sustain. The VESC doesn't force the wheel past the traction limit — the current cap prevents it.

Result: yaw correction gets "as much as the tire can give" and no more. No explicit priority logic needed — the physics and the VESC current limit handle it naturally.

### What if one wheel loses grip?

The left wheel hits a slippery patch. Its RPM starts rising above target (less friction to resist). The VESC sees the overshoot and reduces current to pull RPM back down. Meanwhile the right wheel maintains its target normally.

The asymmetric torque creates a yaw moment. The gyro detects it, the yaw controller adds ΔRPM to correct. Both VESCs independently track their targets. The system self-corrects.

### Priority chain

```
VESC current limit     ALWAYS caps maximum torque (hardware safety)
    ↑
VESC speed PID         tracks target RPM within current limits (traction control)
    ↑
Our yaw correction     adjusts per-wheel RPM target (heading control)
    ↑
Our state machine      sets λ* and mode (race strategy)
```

The VESC is the innermost, fastest layer. It always has the final say on how much current goes to the motor. Our code sits above it, setting targets that the VESC tries to achieve within its physical limits.

---

## Part 11: What This Approach Does NOT Need

| What you DON'T need | Why not |
|---|---|
| External slip PI controller | VESC speed PID does this internally, 20x faster |
| Feedforward current calculation | VESC figures out the current — we just set RPM |
| Anti-windup logic | VESC's internal PID handles this |
| Switching between SET_CURRENT and SET_BRAKE_CURRENT | Speed mode handles both directions — just change the target RPM |
| Speed profile tracking | The slip-based RPM target automatically maximizes acceleration |
| Precomputed d_switch | Replaced by adaptive d_switch (one line of code) |
| MPC / QP solver | The trajectory is trivially bang-bang. The VESC handles traction. See [[control-methods-comparison]] |
| ABS logic | VESC speed PID prevents wheel lockup — if target RPM is above zero, the VESC won't let the wheel stop |

The [[longitudinal-controller]] page describes the older FF+PI+Slip Limiter approach (Method 3 from [[control-methods-comparison]]), and Part 13 below describes the external slip PI approach. Both are valid alternatives if VESC speed mode proves insufficient, but this approach is simpler and leverages the VESC's fast internal loop.

---

## Part 12: Tuning on the Track

### What you need to measure first

Before any tuning, measure these physical parameters (see [[control-deep-dive]] for the full list):

| Parameter | Why it matters | How to measure |
|---|---|---|
| Car mass (m) | VESC current limit calculation | Kitchen scale |
| Wheel radius (r) | RPM conversion (wrong r = wrong slip ratio) | Calipers on tire |
| Motor pole pairs | eRPM conversion (check motor spec sheet) | Motor datasheet or VESC detection |
| Wheelbase (L) | Weight transfer math (braking current limit) | Ruler between axles |

### Tuning process

**Step 1: VESC speed PID (most important)**

With the car on blocks (wheels free):
1. Send a step RPM command and log the response
2. Tune Kp until the RPM tracks the target with fast response and no oscillation
3. Add small Ki if there's a steady-state error
4. This is standard PID tuning — VESC Tool has built-in tools for this

**Step 2: VESC current limits**

Calculate the theoretical traction limit from [[tire-friction-model]] and set max motor current slightly above it. The VESC will never exceed this, even if the speed PID wants to.

**Step 3: Find λ***

On the actual track (lona PVC, fan at 100%):
1. Start with λ* = 0.05 (conservative)
2. Run the car, log actual acceleration
3. Increase λ* in steps of 0.01
4. The λ* that produces the highest acceleration is your optimum
5. Expect 0.05-0.12 (must be measured, not assumed)

**Step 4: Find λ*_brake**

Same process during braking:
1. Start with |λ*_brake| = 0.03 (very conservative)
2. Increase until braking performance peaks
3. Watch for signs of rear instability (car rotating during braking)
4. Back off if unstable — braking stability matters more than braking distance

**Step 5: Tune LAUNCH_ERPM**

The fixed RPM used for the first ~30 ms:
1. Start low — just enough to get the wheels turning
2. Increase until you see the first hint of wheel spin from standstill
3. Back off 20%

**Step 6: Tune adaptive d_switch margin**

1. Run at full speed, check where the car stops
2. Overshoot → increase margin (use 70% of a_brake instead of 80%)
3. Stop too early → decrease margin
4. Target: consistent stops in the 0.5 m bonus zone

**Step 7: Tune yaw Kp**

1. Give the car a slight initial misalignment and run it
2. If it corrects quickly without oscillating → good
3. If it oscillates side to side → reduce Kp
4. If it drifts out of lane → increase Kp

### What to log

Every control cycle (1 kHz), record to a RAM buffer and dump after the run:

```c
typedef struct {
    uint32_t time_us;         // timestamp
    float v_hat;              // EKF velocity estimate
    float d_hat;              // EKF distance estimate
    float omega_z;            // yaw rate from gyro
    float eRPM_target_L;     // what we commanded
    float eRPM_target_R;
    float eRPM_actual_L;     // what the VESC reports
    float eRPM_actual_R;
    float I_actual_L;        // current the VESC is actually pushing
    float I_actual_R;
    float dRPM_yaw;          // yaw correction applied
} ControlLog;
```

At 1 kHz for a 1.2 s race, that's ~1200 samples × 48 bytes ≈ 58 KB. Fits easily in the Pico's 520 KB RAM. Dump via Wi-Fi after the run.

**Key plots for tuning:**
- **eRPM_target vs eRPM_actual** per wheel — shows how well the VESC tracks the target. Gap = the VESC is current-limited (traction limited). This is good — it means the tires are working at their limit.
- **I_actual** over time — shows the torque profile. Should be high during launch, transition smoothly to braking.
- **Computed λ from eRPM_actual and v̂** — the actual slip ratio achieved. Should be close to λ*.

---

## Part 13: Alternative — External Slip PI (Current Mode)

If VESC speed mode doesn't work well (e.g., the speed PID oscillates, or you need finer control over the torque transitions), you can switch to **current mode** and implement the slip controller externally on the Pico.

In this approach, you send `COMM_SET_CURRENT` instead of `COMM_SET_RPM`, and your code computes the current directly:

```c
typedef struct {
    float lambda_star;     // target slip ratio
    float Kp;              // proportional gain (A per unit slip)
    float Ki;              // integral gain
    float integral;        // integrator state
    float integral_limit;  // anti-windup clamp
    float I_output;        // controller output
} SlipPI;

void slip_pi_update(SlipPI *pi, float lambda_measured, float dt) {
    float error = pi->lambda_star - lambda_measured;
    pi->integral += error * dt;
    pi->integral = clampf(pi->integral, -pi->integral_limit, pi->integral_limit);
    pi->I_output = pi->Kp * error + pi->Ki * pi->integral;
}
```

Each wheel gets its own SlipPI instance. The output is added to a feedforward base current:

```c
float I_ff = a_target * CAR_MASS * WHEEL_R / MOTOR_KT;  // physics estimate
float I_cmd_L = I_ff + delta_I_yaw + slip_L.I_output;
float I_cmd_R = I_ff - delta_I_yaw + slip_R.I_output;
vesc_set_current(I_cmd_L);
vesc_set_current_can(1, I_cmd_R);
```

### Trade-offs

| | VESC Speed Mode (primary) | Current Mode + External Slip PI |
|---|---|---|
| **Inner loop rate** | 20-30 kHz (VESC internal) | 1 kHz (our code on Pico) |
| **Our code complexity** | ~40 lines | ~80 lines |
| **Tuning** | VESC PID gains + λ* | Our Kp, Ki + feedforward + λ* |
| **Visibility** | VESC is a black box — you see RPM in/out | You see every current command |
| **Accel/brake transition** | Seamless — just change target RPM | Must switch between SET_CURRENT and SET_BRAKE_CURRENT, reset integrators |
| **Direct torque control** | No — VESC decides the current | Yes — you command exact amps |

**Recommendation:** start with VESC speed mode. It's simpler, faster, and the VESC PID is well-tested. Only switch to current mode if you need more control than speed mode provides — for instance, if the VESC speed PID oscillates under the specific load dynamics of the dragster and can't be tuned out.

---

## Part 14: Summary — Why This Architecture

```
What matters most           → What handles it
─────────────────────────     ──────────────────────────
Maximizing traction          VESC speed PID (tracks optimal slip RPM)
Not spinning wheels          VESC speed PID + current limit
Not locking wheels           VESC speed PID (target RPM > 0 during braking)
Staying straight             Yaw PD (ΔRPM from gyro)
When to brake                Adaptive d_switch (one line of code)
```

Our code computes **what each wheel should do** (target RPM). The VESC figures out **how to do it** (current modulation). This separation keeps our code simple (~40 lines) while leveraging the VESC's fast, proven internal control loop.

The architecture matches the hierarchical pattern used by top Formula Student Driverless teams (AMZ/ETH Zurich, TU Munich, KA-RaceIng), simplified for a straight-line race. See [[control-methods-comparison]] for why this was chosen over MPC and other approaches.

---

## Related Pages

- [[control-deep-dive]] — master page for the control system, includes block diagrams and numerical estimates
- [[control-methods-comparison]] — why this approach over MPC, MPCC, pure PID, etc.
- [[tire-friction-model]] — the physics behind μ, F_z, and why the fan matters
- [[weight-transfer-analysis]] — why braking grip is only 45% of acceleration grip
- [[ekf-state-estimator]] — the state estimator that feeds v̂ to the slip controller
- [[ekf-design-detail]] — full EKF implementation with adaptive-R for slip detection
- [[yaw-controller]] — detailed yaw PD design and gain selection
- [[fan-ramp-strategy]] — fan is pre-spun to 100%, giving constant traction limits
- [[longitudinal-controller]] — the older FF+PI+Slip Limiter approach (Method 3)
- [[linear-mpc-implementation]] — upgrade path if adaptive d_switch proves insufficient
- [[vesc-communication]] — how commands reach the motors
