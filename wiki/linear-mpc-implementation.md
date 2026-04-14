---
title: Linear MPC Implementation Guide
type: analysis
created: 2026-04-07
updated: 2026-04-07
sources: [CAR_SPEC.md, assets]
tags: [mpc, control, implementation, qp, core-research]
---

# Linear MPC Implementation Guide

A step-by-step guide to implementing a 1D longitudinal MPC for the dragster on the Pico 2 W. This is **Method 4** from [[control-methods-comparison]] — the natural upgrade from the FF+PI+Slip approach if stop precision proves insufficient.

---

## Part 1: Problem Formulation

### Why 1D is enough

The dragster runs a straight line. Lateral control (yaw) stays as a separate PD loop on the gyro (see [[yaw-controller]]). The MPC only handles **longitudinal motion**: how hard to accelerate or brake at each moment to minimize race time while stopping in the right place.

### State and input

```
State:  x = [d]    (distance, 1D — velocity is implicit from input history)
              [v]    (velocity)

Input:  u = a       (commanded acceleration, scalar)
```

We use acceleration as the input (not motor current) to keep the dynamics linear. The mapping to VESC current happens after the optimizer:

```
I_motor = a · m · r / K_t
```

### Discrete dynamics

At sample time dt:

```
x(k+1) = A·x(k) + B·u(k)

A = [1  dt]     B = [0.5·dt²]
    [0   1]         [dt     ]
```

(Using `0.5·dt²` in the position row for better accuracy — this is the exact integral assuming constant acceleration over dt.)

These are **constant matrices** — the system is linear time-invariant. This is the key simplification: no linearization needed at each step, unlike MPCC.

### Constraints

**Input bounds** (traction limits — constant since fan is pre-spun):
```
-a_brake ≤ u(k) ≤ a_max       for all k = 0, ..., N-1
```

**State bounds**:
```
v(k) ≥ 0                       for all k (no reverse)
d(k) ≤ D_stop                  for all k (don't overshoot)
```

**Terminal constraint** (must be nearly stopped at end of horizon, if horizon reaches stop zone):
```
v(N) ≤ v_terminal              (e.g., 0.5 m/s)
```

### Cost function

The objective is: go fast, stop precisely, smooth inputs.

```
min  Σ_{k=0}^{N-1} [ -q_v·v(k) + r·Δu(k)² ] + q_terminal·v(N)²
```

Where:
- `-q_v·v(k)`: reward high speed (= minimize race time)
- `r·Δu(k)²`: penalize input changes (smooth torque transitions, Δu = u(k) - u(k-1))
- `q_terminal·v(N)²`: penalize terminal speed (encourage stopping)

**Important**: the balance between `-q_v·v(k)` (go fast) and `q_terminal·v(N)²` (stop) is what makes the MPC automatically find the braking point. No need to precompute d_switch — the optimizer discovers it.

### Rewriting as a standard QP

A QP has the form: `min 0.5·z'·H·z + f'·z  subject to  A_ineq·z ≤ b_ineq`

We can eliminate states using the dynamics (condense the problem) and optimize over inputs only.

---

## Part 2: Condensed QP Formulation

### State prediction (eliminate states)

Given initial state x₀ = [d₀, v₀]', all future states are linear in the input sequence U = [u(0), u(1), ..., u(N-1)]':

```
X = S·x₀ + T·U
```

Where X = [x(1)', x(2)', ..., x(N)']' is the stacked state vector (2N × 1), and:

```
S = [A      ]        T = [B        0        0    ...]
    [A²     ]            [A·B      B        0    ...]
    [A³     ]            [A²·B    A·B       B    ...]
    [⋮      ]            [⋮                       ⋮ ]
    [Aᴺ     ]            [Aᴺ⁻¹·B  Aᴺ⁻²·B  ...  B ]
```

S is (2N × 2), T is (2N × N). These are **precomputed once** at startup since A and B are constant.

### Cost in terms of U only

Substituting X = S·x₀ + T·U into the cost function:

**Speed reward term** (`-q_v · Σ v(k)`):

Extract velocities from X using a selection matrix C_v (picks every second row):
```
Σ v(k) = c_v' · X = c_v' · (S·x₀ + T·U)
```
This gives a linear term in U.

**Terminal speed penalty** (`q_terminal · v(N)²`):

```
v(N) = e_vN' · X = e_vN' · (S·x₀ + T·U)
```
Where e_vN picks the last velocity. Squaring gives a quadratic in U.

**Input smoothness** (`r · Σ Δu(k)²`):

```
ΔU = D_diff · U - d₀
```
Where D_diff is the first-difference matrix and d₀ = [u_prev, 0, ..., 0]' accounts for the previous input.

```
D_diff = [ 1  0  0  0 ...]
         [-1  1  0  0 ...]
         [ 0 -1  1  0 ...]
         [ ⋮            ]
```

The smoothness cost is: `r · (D_diff·U - d₀)' · (D_diff·U - d₀)` — quadratic in U.

### Combined QP

```
min  0.5 · U' · H · U + f' · U

H = 2·r·D_diff'·D_diff + 2·q_terminal·(e_vN'·T)'·(e_vN'·T)     (N × N, symmetric positive definite)
f = -q_v·(c_v'·T)' + 2·q_terminal·(e_vN'·T)'·(e_vN'·S·x₀) - 2·r·D_diff'·d₀
```

Subject to:

```
-a_brake ≤ U ≤ a_max                              (2N bound constraints)
C_v · (S·x₀ + T·U) ≥ 0                            (N velocity non-negative constraints)
C_d · (S·x₀ + T·U) ≤ D_stop · ones                (N distance constraints)
```

The inequality constraints can be written as `G·U ≤ h` where G and h are assembled from the above.

### Dimensions

With N = 20 (200 ms horizon at dt = 10 ms):

| Matrix | Size | Storage (float32) |
|---|---|---|
| H | 20 × 20 | 400 floats = 1.6 KB |
| T | 40 × 20 | 800 floats = 3.2 KB |
| S | 40 × 2 | 80 floats |
| G | ~60 × 20 | 1200 floats = 4.8 KB |
| Total working memory | | ~15 KB |

**This fits comfortably in the Pico 2 W's 520 KB RAM.**

---

## Part 3: QP Solver — Projected Gradient Descent

For a small dense QP (20 variables, ~60 constraints), a projected gradient descent solver is the simplest viable option. No external libraries needed — it's ~80 lines of C.

### Algorithm

```
Input: H, f, bounds (lb, ub), max_iter, tolerance
Output: U* (optimal input sequence)

1. Initialize U = U_warm (previous solution shifted by one step)
2. Compute step size: α = 1.0 / max_eigenvalue(H)
   (precompute once — H is constant if q weights are constant)
3. For iter = 1 to max_iter:
     gradient = H·U + f
     U_new = U - α · gradient
     U_new = clamp(U_new, lb, ub)          // project onto box constraints
     U_new = project_velocity(U_new, x₀)   // enforce v ≥ 0 (see below)
     if |U_new - U| < tolerance: break
     U = U_new
4. Return U
```

### Handling velocity constraints

The velocity non-negativity constraint `v(k) ≥ 0` is a state constraint, not a simple box constraint on U. Two approaches:

**Approach A (simple):** After each gradient step, forward-simulate the trajectory. If any v(k) < 0, clip the acceleration at that step to prevent velocity going negative:

```c
void project_velocity(float *U, float d0, float v0, int N, float dt) {
    float v = v0;
    for (int k = 0; k < N; k++) {
        float v_next = v + U[k] * dt;
        if (v_next < 0.0f) {
            U[k] = -v / dt;  // exactly stops at zero
            v_next = 0.0f;
        }
        v = v_next;
    }
}
```

**Approach B (penalty):** Add a large penalty for v < 0 to the cost function, avoiding explicit constraint handling. Less precise but simpler.

**Recommendation**: Approach A. It's exact, cheap, and only adds N multiplications per iteration.

### Warm-starting

The key to making MPC fast: initialize each solve with the previous solution, shifted by one step.

```c
void warm_start(float *U, float *U_prev, int N) {
    // Shift left by one: previous u(1) becomes new u(0), etc.
    for (int k = 0; k < N - 1; k++)
        U[k] = U_prev[k + 1];
    // Last input: repeat the previous last input
    U[N - 1] = U_prev[N - 1];
}
```

With warm-starting, the solver typically converges in **3-10 iterations** instead of 50+. At 20 variables, each iteration is ~20×20 matrix-vector multiply = 400 multiply-adds. Total: ~4000 multiply-adds per MPC solve = **< 0.1 ms on Pico 2 W**.

---

## Part 4: Complete Implementation

### Data structures

```c
#define MPC_N       20      // horizon steps
#define MPC_DT      0.01f   // 10 ms sample time
#define MPC_NX      2       // states: [d, v]
#define MPC_NU      1       // input: acceleration

typedef struct {
    // Precomputed matrices (computed once at init)
    float H[MPC_N * MPC_N];     // Hessian (symmetric, store full for simplicity)
    float T[MPC_NX * MPC_N * MPC_N]; // state prediction matrix
    float S[MPC_NX * MPC_N * MPC_NX]; // initial state propagation
    float alpha;                 // gradient step size (1/max_eigenvalue(H))

    // Problem data (updated each call)
    float f[MPC_N];             // linear cost vector
    float lb[MPC_N];            // lower bounds (-a_brake for all)
    float ub[MPC_N];            // upper bounds (+a_max for all)

    // Solver state
    float U[MPC_N];             // current solution (warm-started)
    float U_prev[MPC_N];        // previous solution

    // Parameters
    float a_max;                // traction-limited max acceleration
    float a_brake;              // traction-limited max braking
    float D_stop;               // stop target distance
    float q_v;                  // speed reward weight
    float q_terminal;           // terminal speed penalty weight
    float r_smooth;             // input smoothness weight
    float m;                    // car mass
    float K_t;                  // motor torque constant
    float wheel_r;              // wheel radius

    int max_iter;               // max solver iterations
    float tolerance;            // convergence tolerance
} MPC_Controller;
```

### Initialization (once at startup)

```c
void mpc_init(MPC_Controller *mpc) {
    float dt = MPC_DT;
    int N = MPC_N;

    // Build A, B matrices
    float A[4] = {1, dt, 0, 1};           // [1 dt; 0 1]
    float B[2] = {0.5f * dt * dt, dt};     // [0.5dt²; dt]

    // Build S and T matrices by repeated multiplication
    // S(k) = A^k,  T(k,j) = A^(k-j-1) · B  for j < k
    build_prediction_matrices(mpc->S, mpc->T, A, B, N);

    // Build Hessian H
    // H = 2·r·D'D + 2·q_terminal·(T_vN)'·(T_vN)
    build_hessian(mpc->H, mpc->T, N, mpc->r_smooth, mpc->q_terminal);

    // Compute step size (inverse of largest eigenvalue of H)
    // For a small matrix, power iteration works fine
    mpc->alpha = 1.0f / estimate_max_eigenvalue(mpc->H, N);

    // Set bounds
    for (int k = 0; k < N; k++) {
        mpc->lb[k] = -mpc->a_brake;
        mpc->ub[k] = mpc->a_max;
    }

    // Zero initial solution
    memset(mpc->U, 0, sizeof(mpc->U));
}
```

### Solve (called at each control step, ~100 Hz)

```c
float mpc_solve(MPC_Controller *mpc, float d_current, float v_current) {
    int N = MPC_N;
    float x0[2] = {d_current, v_current};

    // 1. Update linear cost vector f (depends on current state)
    update_cost_vector(mpc->f, mpc->S, mpc->T, x0, N,
                       mpc->q_v, mpc->q_terminal, mpc->r_smooth,
                       mpc->U_prev[0]);  // previous u for smoothness

    // 2. Warm-start from previous solution
    warm_start(mpc->U, mpc->U_prev, N);

    // 3. Projected gradient descent
    float grad[MPC_N];
    for (int iter = 0; iter < mpc->max_iter; iter++) {
        // gradient = H·U + f
        mat_vec_mul(mpc->H, mpc->U, grad, N, N);
        for (int k = 0; k < N; k++)
            grad[k] += mpc->f[k];

        // Gradient step
        float delta_norm = 0.0f;
        for (int k = 0; k < N; k++) {
            float u_new = mpc->U[k] - mpc->alpha * grad[k];

            // Project onto bounds
            if (u_new > mpc->ub[k]) u_new = mpc->ub[k];
            if (u_new < mpc->lb[k]) u_new = mpc->lb[k];

            delta_norm += (u_new - mpc->U[k]) * (u_new - mpc->U[k]);
            mpc->U[k] = u_new;
        }

        // Project velocity non-negativity
        project_velocity(mpc->U, x0[1], N, MPC_DT);

        // Check convergence
        if (delta_norm < mpc->tolerance * mpc->tolerance)
            break;
    }

    // 4. Save solution for warm-starting next call
    memcpy(mpc->U_prev, mpc->U, sizeof(mpc->U));

    // 5. Return first input (receding horizon)
    return mpc->U[0];
}
```

### Integration with VESC

The MPC outputs acceleration. Convert to motor current:

```c
// In the main control loop (Core 1, 100 Hz):
float a_cmd = mpc_solve(&mpc, ekf.d, ekf.v);

// Convert acceleration to motor current
float I_cmd = a_cmd * mpc.m * mpc.wheel_r / mpc.K_t;

// Apply yaw correction (unchanged from Method 3)
float I_left  = I_cmd + delta_I_yaw;
float I_right = I_cmd - delta_I_yaw;

// Send to VESCs
if (a_cmd >= 0) {
    vesc_send_current(I_left);
    vesc_send_current_can(1, I_right);
} else {
    vesc_send_current_brake(-I_left);
    vesc_send_current_brake_can(1, -I_right);
}
```

### Slip limiter (still needed!)

The MPC respects traction bounds in its plan, but the actual traction limit may differ from the assumed a_max/a_brake. The slip limiter from Method 3 remains as a safety override:

```c
// After MPC solve, before sending to VESC:
if (fabsf(ekf.slip_ratio) > SLIP_THRESHOLD) {
    float reduction = 1.0f - K_SLIP * (fabsf(ekf.slip_ratio) - SLIP_THRESHOLD);
    if (reduction < 0.1f) reduction = 0.1f;
    I_left  *= reduction;
    I_right *= reduction;
}
```

---

## Part 5: Tuning Guide

### Weight selection

| Weight | Role | Starting value | Effect of increasing |
|---|---|---|---|
| `q_v` | Speed reward | 1.0 | More aggressive acceleration, later braking |
| `q_terminal` | Terminal speed penalty | 100.0 | Earlier braking, more conservative stopping |
| `r_smooth` | Input smoothness | 0.01 | Smoother torque transitions, slightly slower |

**The critical ratio is `q_v / q_terminal`.** This determines the braking point:
- Too high → brakes too late → overshoots stop zone
- Too low → brakes too early → slower race time
- Start with q_terminal = 100·q_v and adjust

### Horizon length

| N | Horizon (at dt=10ms) | Trade-off |
|---|---|---|
| 10 | 100 ms | Too short — can't plan braking from high speed |
| 20 | 200 ms | Good default — sees far enough to plan the stop |
| 30 | 300 ms | Better planning but more compute |
| 50 | 500 ms | Sees almost the entire braking phase |

**Recommendation**: start with N=20. If stop precision is poor, increase to 30-40.

The horizon must be long enough that the terminal constraint "v(N) ≈ 0" is reachable. At peak speed (17.4 m/s) with a_brake = 21 m/s², full braking takes 0.83 s. A 200 ms horizon can't see the full stop — but it doesn't need to. The MPC only needs to decide "accelerate or start braking?" at each step. Once braking starts, the horizon shrinks relative to the remaining distance and the terminal constraint kicks in naturally.

### MPC update rate

The MPC doesn't need to run at the full 1 kHz control rate. Options:

| Rate | Period | Compute budget |
|---|---|---|
| 100 Hz | 10 ms | 10 ms — very comfortable |
| 200 Hz | 5 ms | 5 ms — still fine |
| 50 Hz | 20 ms | 20 ms — generous |

Between MPC solves, the previous solution's next input can be applied (zero-order hold), or the Method 3 feedforward+PI can run as an inner loop.

**Recommended architecture**:
```
Core 0 (1 kHz): EKF predict/update
Core 1 (1 kHz): Yaw controller + slip limiter + VESC commands
Core 1 (100 Hz): MPC solve → updates a_cmd target for inner loop
```

---

## Part 6: Testing Strategy

### Step 1: Simulate first

Before running on the Pico, test the MPC in Python/MATLAB:
1. Implement the QP with the same matrices
2. Simulate a full race (10.5 m, start from rest)
3. Verify: does it accelerate then brake? Does it stop in the right place?
4. Plot: v(t), d(t), u(t) — should look like the bang-bang profile
5. Add noise to the plant (random traction variation) — does the MPC adapt?

```python
# Minimal Python MPC simulation (pseudocode)
import numpy as np
from scipy.optimize import minimize

def simulate_mpc_race():
    d, v = 0.0, 0.0
    dt = 0.01
    D_stop = 10.5
    a_max, a_brake = 46.1, 21.0
    N = 20

    trajectory = []
    for step in range(500):  # 5 seconds max
        # Solve MPC
        a_cmd = solve_mpc_qp(d, v, N, dt, a_max, a_brake, D_stop)

        # Apply to plant (with optional noise)
        a_actual = a_cmd * (1 + 0.05 * np.random.randn())
        d += v * dt + 0.5 * a_actual * dt**2
        v += a_actual * dt
        v = max(v, 0)

        trajectory.append((d, v, a_cmd))
        if d >= D_stop and v < 0.05:
            break

    return trajectory
```

### Step 2: Fixed-point test on Pico

Compile the C implementation, run it in a test harness (no motors):
1. Feed it simulated EKF data
2. Verify the solver converges in < 10 iterations
3. Measure wall-clock time per solve
4. Target: < 1 ms per solve (should achieve < 0.1 ms)

### Step 3: Hardware-in-the-loop

Connect to VESCs with wheels off the ground:
1. MPC commands current, VESC reports RPM
2. Verify the current commands are reasonable
3. Check that the acceleration/braking transitions are smooth
4. Verify slip limiter still works

### Step 4: Track testing

1. First runs: use conservative a_max and a_brake (50% of estimated)
2. Gradually increase toward actual traction limits
3. Compare stop precision vs Method 3 (FF+PI+Slip)

---

## Part 7: Fallback Strategy

If the MPC solver fails to converge (e.g., numerical issue, unexpected state), fall back to Method 3:

```c
float get_acceleration_command(MPC_Controller *mpc, EKF_State *ekf) {
    float a_cmd = mpc_solve(mpc, ekf->d, ekf->v);

    // Sanity check
    if (isnan(a_cmd) || isinf(a_cmd) ||
        a_cmd > mpc->a_max * 1.1f ||
        a_cmd < -mpc->a_brake * 1.1f) {
        // Fallback: Method 3 (bang-bang + adaptive d_switch)
        float d_stop_needed = ekf->v * ekf->v / (2.0f * mpc->a_brake);
        if (ekf->d + d_stop_needed >= mpc->D_stop) {
            a_cmd = -mpc->a_brake;  // brake NOW
        } else {
            a_cmd = mpc->a_max;     // full send
        }
    }

    return a_cmd;
}
```

This is trivially cheap and guarantees the car always has a valid command.

---

## Summary: What to Build

| Component | Lines of C (est.) | Difficulty |
|---|---|---|
| Matrix builders (S, T, H) | ~80 | Medium — index arithmetic |
| Cost vector update | ~30 | Easy |
| Projected gradient solver | ~40 | Easy |
| Velocity projection | ~15 | Easy |
| Warm start | ~5 | Trivial |
| VESC integration | ~20 | Easy (reuse Method 3) |
| Fallback controller | ~15 | Trivial |
| **Total** | **~200** | |

The entire MPC implementation is ~200 lines of C with no external dependencies. No Eigen, no OSQP, no dynamic allocation. Just float arrays and loops.

## Related Pages

- [[control-methods-comparison]] — why and when to use MPC vs simpler methods
- [[control-deep-dive]] — complete control system architecture
- [[longitudinal-controller]] — Method 3 (FF+PI+Slip) that this replaces/augments
- [[speed-profile-calculator]] — the bang-bang reference (MPC discovers this automatically)
- [[tire-friction-model]] — provides a_max and a_brake for constraint bounds
- [[yaw-controller]] — runs alongside MPC (unchanged)
- [[ekf-state-estimator]] — provides d, v inputs to MPC
- [[vesc-communication]] — how commands reach the motors
