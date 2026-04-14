---
title: Control Methods Comparison — Deep Dive
type: comparison
created: 2026-04-06
updated: 2026-04-06
sources: [MPCC-master, "Bang–bang control - Wikipedia.md", "Group Chat That's All Fun & Games.md", 1711.07300v1.pdf, assets]
tags: [control, comparison, mpc, mpcc, bang-bang, pid, core-research]
---

# Control Methods Comparison — Deep Dive

A thorough analysis of control approaches considered for the dragster, from simplest to most complex. For each method: what it is, how it works mathematically, what it would look like on this car, and why it does or doesn't fit.

---

## Method 1: Open-Loop Bang-Bang

### The idea

The minimum-time solution for a point-to-point problem with bounded acceleration is provably bang-bang: maximum acceleration until a switching point, then maximum braking. No feedback during execution.

### Mathematical formulation

Given distance D, max acceleration a⁺, max braking a⁻:

```
Switching point:   d_sw = D · a⁻ / (a⁺ + a⁻)
Peak velocity:     v_pk = √(2·D·a⁺·a⁻ / (a⁺ + a⁻))
Total time:        t = v_pk · (1/a⁺ + 1/a⁻)
```

The control law is trivial:
```
u(d) = +a⁺   if d < d_sw
       -a⁻   if d ≥ d_sw
```

### What it looks like for the dragster

Using placeholder estimates (a⁺ = 46 m/s², a⁻ = 21 m/s², D = 10.5 m):

| Phase | Duration | Distance | Speed range |
|---|---|---|---|
| Full accel | 0.38 s | 3.29 m | 0 → 17.4 m/s |
| Full brake | 0.83 s | 7.21 m | 17.4 → 0 m/s |

### Strengths

- **Optimality guarantee**: if a⁺ and a⁻ are exact and constant, this is mathematically the fastest possible
- **Zero computation**: precompute d_sw once, store a single float
- **Zero latency**: no solver, no iteration, no real-time compute delay
- **Intuitive**: easy to explain, easy to debug

### Weaknesses

- **No feedback**: if the car slips, hits a rough patch, or the fan underperforms, the open-loop plan is wrong and can't adapt
- **Assumes constant limits**: a⁺ and a⁻ actually vary — fan spin-up takes 400 ms (reduced a⁺ at launch), weight transfer depends on current deceleration, tire temperature drifts
- **No slip control**: can command more torque than the tires can handle
- **No lane keeping**: zero lateral authority
- **Fragile stop precision**: the switching point depends on parameter accuracy. A 5% error in a⁻ shifts the stop point by ~0.35 m — almost the entire 0.5 m bonus zone

### Verdict

**Not usable standalone**, but the optimal plan is the right *reference trajectory*. You want to compute the bang-bang plan and then track it with feedback — which is what Methods 3 and 4 do.

---

## Method 2: PID Speed Control (Baseline Feedback)

### The idea

Set a target speed and let a PID controller drive the VESC current to match. Different target speeds for different phases (e.g., "accelerate to 15 m/s, then brake to 0").

### Mathematical formulation

```
e(t) = v_target - v_measured
I_cmd = K_p·e + K_i·∫e dt + K_d·(de/dt)
```

### What it looks like for the dragster

A typical approach would be:
1. Target v = v_max during acceleration
2. At some distance threshold, switch to target v = 0 (braking)
3. PID manages the current command

### Strengths

- **Feedback**: adapts to actual conditions, not just a precomputed plan
- **Simple to implement**: PID is well-understood, easy to tune
- **Handles disturbances**: friction variation, motor asymmetry, fan performance — the feedback loop compensates

### Weaknesses

- **No feedforward**: a pure PID starts with zero output and ramps up based on error. At launch, this means delayed response — the controller waits for the car to be "behind" before commanding torque. Wastes the first ~50-100 ms
- **Suboptimal trajectory**: the PID tracks a fixed speed target, not a time-optimal distance-velocity profile. It doesn't know the relationship between current speed, remaining distance, and optimal deceleration
- **No explicit slip management**: if you set v_target too high and the wheels spin, the PID sees the wheel speed (from VESC) jumping toward target and thinks everything is fine — but the car is actually slipping
- **Braking trigger still open-loop**: you still need to decide *when* to switch from "go fast" to "stop." The PID doesn't compute this

### Verdict

Better than open-loop bang-bang, but leaves performance on the table. The main issue is that PID alone doesn't understand the *distance-velocity relationship* — it tracks speed, not a trajectory.

---

## Method 3: Feedforward + PI + Slip Limiter (Team's Chosen Approach)

### The idea

Combine the strengths of Methods 1 and 2. Use the bang-bang plan as a feedforward reference trajectory, add PI feedback for tracking, and layer a slip limiter on top.

### Mathematical formulation

**Speed profile** (from [[speed-profile-calculator]]):
```
v_ref(d) = √(2·a⁺·d)           if d ≤ d_sw
           √(2·a⁻·(D - d))     if d > d_sw
```

**Feedforward** (physics-based current):
```
I_ff = a_target · m · r / K_t
```

**Feedback** (PI on speed error):
```
I_fb = K_p·(v_ref - v̂) + K_i·∫(v_ref - v̂) dt
```

**Slip limiter** (overrides):
```
if |λ| > λ_thresh:
    I_cmd = (I_ff + I_fb) · (1 - K_s·(|λ| - λ_thresh))
else:
    I_cmd = I_ff + I_fb
```

**Yaw correction** (separate PD loop on gyro):
```
I_left  = I_cmd + K_yaw·ω_z
I_right = I_cmd - K_yaw·ω_z
```

### What it looks like for the dragster

This is the full [[longitudinal-controller]] + [[yaw-controller]] + [[traction-control]] system documented elsewhere in the wiki. The EKF provides v̂, d, ψ, ω_z, and λ.

### Strengths

- **Near-optimal trajectory**: follows the time-optimal plan closely
- **Immediate response**: feedforward commands the right current from time zero — no error accumulation needed
- **Slip protection**: the slip limiter prevents wheel spin during launch and lockup during braking
- **Heading control**: yaw PD keeps the car in lane
- **Simple compute**: all of this runs trivially at 1 kHz on the Pico 2 W — addition, multiplication, one square root
- **Incremental tuning**: each layer can be tuned independently. Start with feedforward only, add PI, then slip limiter, then yaw

### Weaknesses

- **Decoupled controllers**: the longitudinal and yaw controllers don't coordinate. In theory, aggressive yaw correction could starve one wheel of torque and cause slip on the other. MPC would unify these
- **Fixed profile**: the speed profile is precomputed with assumed a⁺/a⁻. Since the fan is pre-spun to 100% before the start, the traction limits are constant — but if the actual μ differs from the estimate, the plan is suboptimal. The PI adapts the tracking, but the *plan* is still wrong
- **No constraint awareness**: the slip limiter is reactive (responds to detected slip) rather than predictive (avoids slip before it happens). MPC can anticipate constraint violations
- **d_switch is pre-committed**: once the braking point is set, it can't be revised mid-run based on actual speed and remaining distance. If the car is faster than expected at d_switch, it will overshoot

### Potential enhancement: adaptive d_switch

A simple upgrade to address the last weakness:

```
d_switch_adaptive = d_current + v̂² / (2 · a⁻_conservative)
if d_switch_adaptive ≥ D_stop:
    trigger braking NOW
```

This continuously checks "can I still stop in time?" and triggers braking when the answer is "barely." Costs one floating-point division per control step. This gives some of MPC's "re-planning" benefit at near-zero computational cost.

### Verdict

**The chosen approach.** Right balance of performance, simplicity, and robustness for a straight-line sprint on a microcontroller. The adaptive d_switch enhancement is recommended.

---

## Method 4: Linear MPC (Longitudinal Only)

### The idea

At each timestep, solve a small optimization problem: "given my current speed and distance, what current commands over the next N steps minimize race time while respecting traction constraints and stop distance?"

### Mathematical formulation

**State**: x = [d, v]ᵀ
**Input**: u = [I_motor] (current)
**Dynamics** (discrete, dt = 10 ms):
```
d(k+1) = d(k) + v(k)·dt
v(k+1) = v(k) + (I_motor·K_t/(m·r) - F_rolling/m)·dt
```

**Objective**: minimize time to cross finish, or equivalently, maximize final distance
```
min  -d(N)
```

**Constraints**:
```
0 ≤ I_motor ≤ I_max(k)              (traction limit, varies with fan state)
v(k) ≥ 0                            (no reverse)
d(N) ≤ D_stop                       (must stop in time)
v(N) ≤ v_tolerance                  (must be nearly stopped)
```

This is a QP (quadratic program) if the dynamics are linear and constraints are linear.

**Horizon**: N = 20-50 steps at 10 ms → 0.2-0.5 s lookahead.

### Computational cost

For a 2-state, 1-input, N=30 horizon QP:
- Variables: 30 input variables + 60 state variables = 90
- Constraints: ~90 bound constraints + 60 dynamics constraints = ~150
- Solve time on a Cortex-M33 @ 150 MHz: estimated **0.5-5 ms** depending on solver

This is tight but possibly feasible on the Pico 2 W. Simple QP solvers like OSQP or a tailored active-set solver could work. An embedded QP solver would need to be compiled for the RP2350.

### Strengths over Method 3

- **Constraint-aware planning**: knows about traction limits, stop distance, and speed limits *ahead of time*. Doesn't just react to violations — avoids them
- **Adaptive re-planning**: every 10 ms, the plan is recomputed based on current state. If traction was worse than expected, the braking point automatically adjusts
- **Time-varying limits**: can naturally handle fan spin-up (traction limit changes over horizon) and weight transfer (braking limit depends on current deceleration)
- **Unified optimal**: no need for separate feedforward/feedback/slip layers — the optimizer handles all of it

### Weaknesses

- **Implementation complexity**: need a QP solver on a Pico 2 W. Requires cross-compiling a solver library or writing one from scratch
- **Tuning opacity**: MPC has many tuning knobs (horizon length, cost weights, constraint tightening, solver tolerances). When it misbehaves, debugging is harder than PID
- **Robustness risk**: if the solver doesn't converge in time, you need a fallback controller anyway (which is... Method 3)
- **Still 1D**: this MPC handles longitudinal only. Yaw would still need a separate controller, losing the "unified" benefit. To get full 2D, you'd need Method 5

### Verdict

**Interesting but premature.** If Method 3 proves insufficient (e.g., frequent overshoot of stop zone due to traction variation), upgrading to a 1D MPC is the natural next step. But Method 3 with adaptive d_switch gives most of the same benefit at a fraction of the complexity.

---

## Method 5: MPCC — Model Predictive Contouring Controller

### The idea

The full racing control framework from ETH Zurich (Liniger et al., 2015). A 2D MPC that follows a reference path as fast as possible while respecting vehicle dynamics, tire limits, and track boundaries.

### Mathematical formulation (from the MPCC repo)

**State** (10-dimensional):
```
x = [X, Y, φ, vx, vy, r, s, D, δ, vs]ᵀ
```
- (X, Y) = global position
- φ = heading
- vx, vy = longitudinal and lateral velocity
- r = yaw rate
- s = progress along reference path (arc length)
- D = duty cycle
- δ = steering angle
- vs = velocity along reference path

**Input** (3-dimensional):
```
u = [dD, dδ, dvs]ᵀ   (rate of change of duty, steering, path velocity)
```

**Vehicle model**: dynamic bicycle with Pacejka tire forces:
```
F_y_front = D_f · sin(C_f · atan(B_f · α_f))
F_y_rear  = D_r · sin(C_r · atan(B_r · α_r))
F_x_rear  = Cm1·D - Cm2·D·vx
```
Where α_f, α_r are front/rear slip angles. The model includes normal force distribution, rolling resistance, and drivetrain dynamics.

**Cost function** (four components):
1. **Contouring error** (qC): penalizes lateral distance from reference path
2. **Lag error** (qL = 500.0, dominant): penalizes longitudinal lag behind the progress state → drives car to go faster
3. **Progress maximization** (-qVs·vs): directly rewards moving forward along the path
4. **Input smoothness** (rD, rδ, rvs): penalizes rate of change of inputs
5. **Side-slip angle** (qBeta): penalizes large body slip angles for stability

**Constraints**:
- Track boundaries (linear half-spaces)
- Tire friction ellipse (rear tire force within friction circle)
- Front slip angle limits
- State and input bounds

**Solver**: linearize dynamics and constraints at each timestep → time-varying QP solved by hpipm over a horizon of N=60 steps at dt=20ms (1.2 s lookahead). Uses SQP (Sequential QP) with 2 iterations per step.

### Computational cost

From the MPCC config and code:
- 10 states × 60 horizon = 600 state variables
- 3 inputs × 60 horizon = 180 input variables
- 3 polytopic constraints × 60 = 180 constraint rows
- Requires: Eigen (matrix library), hpipm (QP solver), and matrix exponential for discretization
- Solve time on a modern PC: 2-10 ms per step
- Solve time on a Pico 2 W: **not feasible** — Eigen alone requires more RAM and compute than the RP2350 can provide. The matrix exponential computation for discretization uses dense 13×13 matrix operations. hpipm needs dynamic memory allocation.

### What would need to change for the dragster

1. **Vehicle model**: replace bicycle + steering with differential drive. Remove δ, add I_left, I_right. This is a different kinematic structure — not a trivial substitution
2. **Fan downforce**: add F_fan(t) to the normal force computation. The MPCC model has a comment `"at this point aero forces could be modeled"` in `getForceNormal()` — it's designed for extension but the dragster's fan is different from aerodynamic downforce (it's ground-effect suction, position-dependent)
3. **Track**: replace the 2D spline path with a 1D straight line (s = d, X = d, Y = 0). This trivializes the contouring error computation and makes the whole 2D framework redundant
4. **Solver**: replace hpipm + Eigen with something that runs on bare-metal ARM Cortex-M33. There is no off-the-shelf option — you'd need to write a custom QP solver
5. **Horizon**: N=60 at dt=20ms gives a 1.2 s lookahead — the entire race. This is clever for a circuit (sees the next corner) but wasteful for a straight line

### The MPCC model parameters (for reference)

From `model.json`, the ETH car (1:43 scale):
```
m = 0.041 kg (41 grams)
Iz = 27.8e-6 kg·m²
lf = 0.029 m (29 mm front axle to CG)
lr = 0.033 m (33 mm rear axle to CG)
car_l = 0.06 m, car_w = 0.03 m
```

The dragster is ~37× heavier, ~5× larger, has no steering, and has active downforce. The model would need to be built from scratch.

### Strengths

- **State-of-the-art for 2D racing**: handles corners, racing lines, overtaking, obstacle avoidance
- **Unified longitudinal + lateral**: one optimizer handles speed and steering simultaneously
- **Rich constraint handling**: tire friction ellipse, track boundaries, slip angle limits all encoded as constraints
- **Mature codebase**: the ETH repo is well-documented with C++ and Matlab implementations

### Weaknesses for the dragster

- **Wrong vehicle model**: bicycle model with front-wheel steering ≠ differential drive
- **Wrong problem structure**: 2D path following on a circuit ≠ 1D straight sprint
- **Computationally impossible on Pico 2 W**: needs Eigen, hpipm, >100 KB RAM for solver state, floating-point matrix exponentials. The RP2350 has 520 KB RAM total, shared with everything else
- **Massively over-specified**: 10 states and 3 inputs for a straight-line car that has 2 effective controls (total current and differential current)
- **Hard to parameterize**: Pacejka tire coefficients (Bf, Cf, Df, Br, Cr, Dr) require specialized tire testing equipment or extensive system identification

### Verdict

**Not suitable.** MPCC is an excellent racing controller for the problem it was designed for (autonomous 1:43 RC cars on circuits). The dragster has a fundamentally different problem structure. Using MPCC here would be like using a GPS-guided cruise missile to hammer a nail — the technology is impressive but the problem doesn't need it.

**What's worth borrowing**: the mental model of "maximize progress subject to traction constraints" is exactly right. The tire constraint formulation (friction ellipse) is useful conceptual background for the slip limiter. And the cost function structure (contouring error + progress maximization) maps to the simpler "track speed profile + minimize race time" in Method 3.

---

## Method 6: Nonlinear MPC (NMPC)

### The idea

Like Method 4/5, but solve the full nonlinear optimization problem instead of linearizing at each step. Handles nonlinear tire models, nonlinear dynamics, and nonlinear constraints directly.

### Why it was mentioned

BournMTHN asked about NMPC. Tra la dier's response: *"nmpc o n é nonlinear. Basicamente o modelo tem saltos no comportamento. Bit of a bitch to model ngl"*

### Why it's not viable

Everything bad about MPC (Methods 4-5) is worse for NMPC:
- Nonlinear optimization is iterative (Newton/SQP) — more compute per step
- No convexity guarantee — may find local optima or fail to converge
- Requires more sophisticated solvers (CasADi, ACADOS, FORCES Pro — none run on Pico 2 W)
- The "nonlinear" aspect (Pacejka tire curves, weight transfer nonlinearity) can be handled approximately by the slip limiter in Method 3

### Verdict

**Not viable.** Even on a powerful computer, NMPC is harder to implement reliably. On a Pico 2 W, it's impossible.

---

## Summary Comparison

| Criterion | Open-Loop Bang-Bang | PID Speed | FF+PI+Slip (chosen) | 1D Linear MPC | MPCC | NMPC |
|---|---|---|---|---|---|---|
| **Time optimality** | Theoretical best | ~85% | ~95% | ~98% | ~99% | ~99% |
| **Feedback** | None | Yes | Yes | Yes | Yes | Yes |
| **Slip handling** | None | Indirect | Explicit limiter | Constraint | Friction ellipse | Full nonlinear |
| **Lane keeping** | None | None | Separate PD | Separate PD | Unified | Unified |
| **Adaptive planning** | None | None | Adaptive d_switch | Full re-plan | Full re-plan | Full re-plan |
| **Compute cost** | 1 float | ~10 ops/step | ~50 ops/step | QP solver (marginal) | **Impossible** | **Impossible** |
| **RAM needed** | 4 bytes | ~20 bytes | ~200 bytes | ~5-20 KB | >100 KB | >100 KB |
| **Implementation time** | 1 hour | 1 day | 1 week | 2-4 weeks | months | months |
| **Tuning parameters** | 2 (a⁺, a⁻) | 3 (K_p, K_i, K_d) | ~10 | ~15 + solver | ~30 + solver | ~30 + solver |
| **Debug transparency** | Trivial | Easy | Easy | Medium | Hard | Hard |
| **Pico 2 W feasibility** | Trivial | Trivial | Trivial | Tight but possible | No | No |

## Recommendation Path

```
Start here ──→ Get this working first ──→ Upgrade if needed
                                               │
1. FF + PI + Slip Limiter                      │
   (Method 3)                                  │
   + adaptive d_switch                         │
                                               ▼
                              2. 1D Linear MPC (Method 4)
                                 Only if Method 3 can't
                                 achieve consistent stops
```

Method 3 with the adaptive d_switch enhancement is the recommended starting point. It's implementable in a week, tunable incrementally, transparent to debug, and runs with huge margin on the Pico 2 W. If testing reveals that the stop precision is insufficient (e.g., traction varies too much run-to-run), upgrading to a 1D MPC is the natural next step.

MPCC and NMPC are **not recommended** for this project, but understanding them is valuable context for the control design philosophy.

---

## Related Pages

- [[control-deep-dive]] — complete control system architecture
- [[longitudinal-controller]] — Method 3 implementation detail
- [[speed-profile-calculator]] — the bang-bang reference trajectory
- [[traction-control]] — slip limiter design
- [[yaw-controller]] — lateral stabilization
- [[bang-bang-control]] — theoretical background
- [[mpcc-reference]] — ETH Zurich MPCC repo details
- [[tire-friction-model]] — traction force budget
- [[ekf-state-estimator]] — state estimation feeding all methods
