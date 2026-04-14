---
title: Wiki Log
type: synthesis
created: 2026-04-06
updated: 2026-04-06
---

# Log

Chronological record of all wiki operations.

## [2026-04-06] init | Wiki initialized
- Created directory structure: `raw/`, `raw/assets/`, `wiki/`.
- Created `CLAUDE.md` schema with full rules, workflows, and conventions.
- Created `wiki/index.md` and `wiki/log.md`.

## [2026-04-06] ingest | Bulk ingest of all initial sources
Sources processed:
- `raw/dragster-2026-main-main/CAR_SPEC.md` — project hardware specification
- `raw/dragster-2026-main-main/rules/Regras da competicao...pdf` — competition rules (via CAR_SPEC extracts)
- `raw/dragster-2026-main-main/src/` — firmware source code (main.c, dragster.h)
- `raw/Group Chat That's All Fun & Games.md` — team Discord main chat
- `raw/Group Chat That's All Fun & Games 1.md` — team Discord thread (fan/mechanical design)
- `raw/Bang–bang control - Wikipedia.md` — bang-bang control reference
- `raw/MPCC-master/` — MPCC autonomous racing repo (ETH Zurich)
- `raw/1711.07300v1.pdf` — MPCC paper (Liniger et al.)
- `raw/assets/*.webp` — CAD screenshots, architecture diagrams, control notes
- `raw/assets/*.png` — wheel sizing analysis screenshot

Pages created (12):
- overview.md (synthesis)
- car-specification.md (source)
- competition-rules.md (source)
- downforce-fan-system.md (entity)
- control-strategy.md (concept)
- ekf-state-estimator.md (concept)
- bang-bang-control.md (source)
- traction-control.md (concept)
- software-architecture.md (concept)
- mpcc-reference.md (source)
- firmware-codebase.md (source)
- pico-gpio-map.md (entity)
- team-discord-chat.md (source)

Pages updated: index.md

## [2026-04-06] analysis | Control system deep dive
Comprehensive control analysis. Created 9 new pages:

Physics & Models:
- tire-friction-model.md — F=μN, traction budget, numerical estimates (a_max=46 m/s², a_brake=21 m/s²)
- weight-transfer-analysis.md — braking/accel asymmetry (ratio=0.45), sensitivity table
- speed-profile-calculator.md — bang-bang trajectory (d_switch=3.29m, v_peak=17.4m/s, t_finish≈1.0s)

Controllers:
- longitudinal-controller.md — feedforward + PI + slip limiter, VESC current commands
- yaw-controller.md — PD on yaw rate, differential torque, ΔI limits
- braking-controller.md — trigger logic, ABS, stop detection, precision analysis
- fan-ramp-strategy.md — pre-spin, ramp schedule, spin-up model

State Estimation:
- ekf-design-detail.md — 5-state EKF, adaptive-R for slip, implementation code sketch

Infrastructure:
- vesc-communication.md — UART protocol, CAN forwarding, telemetry fields, timing budget

Synthesis:
- control-deep-dive.md — master page tying all control topics together

Key findings:
- Fan is worth ~0.7s race time (triples available traction)
- Braking is only 45% of acceleration capability (weight transfer)
- Car spends 31% of distance accelerating, 69% braking
- Estimated race time to finish: ~1.0s, total to stop: ~1.2s
- All numbers are placeholder — depend on unmeasured wheel diameter, mass, μ, CG

## [2026-04-06] comparison | Control methods deep dive
Created control-methods-comparison.md — comprehensive comparison of 6 control approaches:
1. Open-loop bang-bang (optimal reference, no feedback)
2. PID speed control (feedback but no trajectory awareness)
3. FF + PI + slip limiter (chosen approach — near-optimal, simple compute)
4. 1D linear MPC (natural upgrade path if Method 3 insufficient)
5. MPCC (ETH Zurich — wrong vehicle model, impossible on Pico 2 W)
6. NMPC (even more impossible)

Analysis includes: mathematical formulations, MPCC source code analysis (10 states, 3 inputs, N=60 horizon, Pacejka tires, hpipm solver), computational cost estimates, and recommendation path.

Key conclusion: FF+PI+Slip with adaptive d_switch is the right approach. 1D MPC is the upgrade path. MPCC/NMPC are not viable on Pico 2 W.

Also fixed: SPI→I2C contradiction in 3 pages, added missing backlinks to 5 pages (control-deep-dive, ekf-design-detail, fan-ramp-strategy, vesc-communication, control-methods-comparison).

## [2026-04-07] ingest | Fan can be pre-spun before race
New info: the fan can be spun to 100% before the start signal. This is a significant simplification.

Impact — updated 5 pages:
- fan-ramp-strategy.md — revised schedule: fan at 100% from `armed` onward. Added battery budget concern (1300mAh at 40A = ~2 min, must time spin-up after staging)
- speed-profile-calculator.md — fan spin-up delay eliminated. Constant a_max from time zero. Ramp-up sub-phase model no longer needed
- longitudinal-controller.md — launch control simplified. Full current from first step, no fan-fraction ramp
- control-deep-dive.md — race timeline updated: fan at 100% throughout
- control-methods-comparison.md — noted constant traction limits in Method 3 analysis

Key consequence: the simple bang-bang profile with constant a_max and a_brake is now directly valid — no time-varying traction model needed for the baseline controller.

## [2026-04-07] ingest | VESC CAN protocol documentation
Source: `raw/comm_can.md` — official VESC CAN-bus communication docs.

Created:
- vesc-can-protocol.md (source) — full protocol summary: frame format (29-bit extended ID), all 9 simple commands with scaling, 6 status message types with byte layout, timeout behavior, C reference functions

Updated:
- vesc-communication.md — added CAN status messages (broadcast telemetry from second VESC without polling), timeout spec (0.5s), RPM command re-labeled as recommended for speed-mode control, added vesc_send_rpm() to implementation plan, backlinks to new source page

Key findings:
- CAN_PACKET_SET_RPM (ID 3) uses integer eRPM with scale=1 — confirms speed mode is straightforward to use
- CAN status messages allow the second VESC to broadcast telemetry automatically (no polling needed) — more efficient than UART request-response
- Out-of-range values are truncated to configured limits — hardware safety net confirmed
- 0.5s timeout with configurable brake current — safe failsafe behavior

## [2026-04-07] analysis | Recommended control architecture
Created recommended-control-architecture.md — self-contained guide to the recommended control system.

Updated to use **VESC speed mode** as the primary approach: instead of implementing our own slip PI controller in current mode, we send target RPM commands to the VESC. The VESC's internal PID (20-30 kHz) does the torque modulation to track the target — which is computed from v̂ × (1 + λ*). This is implicit slip control using the VESC's fast internal loop.

Architecture: three layers:
1. Target RPM computation (1 kHz) — computes per-wheel eRPM from EKF velocity + optimal slip ratio
2. Yaw PD controller (1 kHz) — differential RPM offset for straight-line stability
3. State machine + adaptive d_switch (100 Hz) — decides accelerate vs brake

External slip PI in current mode documented as alternative (Part 13) if VESC speed mode proves insufficient.

Key design decisions:
- Slip controller is proactive (targets peak grip) not reactive (waits for trouble)
- Per-wheel control handles asymmetric grip and yaw interaction naturally
- Adaptive d_switch replaces precomputed speed profiles and MPC
- Matches architecture used by top Formula Student Driverless teams
- Written for a novice audience with concepts explained from scratch

Page includes: slip ratio explainer, grip curve, full code, layer interaction analysis, conflict resolution, tuning process, logging format.

## [2026-04-07] maintenance | Redundancy cleanup
Systematic review of all 25 wiki pages for redundant information.

Fixes applied:
- control-strategy.md — rewritten as brief summary (~50 lines), detailed content now in control-deep-dive
- overview.md — control section condensed to 2 sentences + links
- downforce-fan-system.md — hardware table replaced with reference to car-specification; fan strategy section references fan-ramp-strategy
- traction-control.md — slip formula replaced with reference to ekf-design-detail
- tire-friction-model.md — weight transfer derivation replaced with reference to weight-transfer-analysis
- fan-ramp-strategy.md — code simplified to match pre-spin strategy; stale time-varying coordination removed
- bang-bang-control.md — added missing cross-links to control-methods-comparison and speed-profile-calculator

Principle: each piece of information has one canonical location; other pages link to it rather than repeating it.

## [2026-04-07] analysis | Linear MPC implementation guide
Created linear-mpc-implementation.md — complete step-by-step guide for implementing 1D longitudinal MPC on Pico 2 W.

Contents:
- Part 1: Problem formulation (2 states, 1 input, linear dynamics)
- Part 2: Condensed QP (eliminate states, optimize over N=20 inputs, ~15 KB RAM)
- Part 3: Projected gradient descent solver (~80 lines of C, no dependencies)
- Part 4: Complete C implementation with data structures, init, solve, VESC integration
- Part 5: Tuning guide (weight selection, horizon length, update rate)
- Part 6: Testing strategy (simulate → fixed-point → HIL → track)
- Part 7: Fallback to Method 3 if solver fails

Key insight: the entire MPC is ~200 lines of C, no external libraries, < 0.1 ms solve time with warm-starting. The MPC automatically discovers the bang-bang braking point — no need to precompute d_switch.

## [2026-04-14] analysis | Strategy decision matrix (all-out vs brake-for-bonus)
Bruno asked for an Excel-style decision tool to choose per-run between going all-out and aiming for the stop bonus, driven by past-run statistics.

Created:
- strategy-decision-matrix.md (analysis) — framework, model (stop_pos ~ N(D_aim+μ, σ²)), decision rule, three worked σ regimes (0.15 / 0.30 / 0.50 m), and DNF safety veto
- strategy-decision-matrix.csv (Excel-ready) — INPUTS block (a_max, a_brake, D_track, past_mu, past_sigma, p_depart_*) + STRATEGIES table with live NORM.DIST formulas for 9 aim points (All-out + 10.10–10.90)

Updated: index.md.

Decision heuristics embedded in the sheet:
- σ ≤ 0.15 → aim 10.30 (center of +1 zone, biased off the DNF tail)
- 0.15 < σ ≤ 0.30 → aim 10.50 (edge so both +1 and +0.5 are in reach)
- σ > 0.30 → aim 10.75 (concede +1) or All-out if opponents also struggling
- Veto any row with P(DNF) > 0.10

Open items: need ≥10 logged runs to trust past_sigma; crash rates per strategy are placeholder guesses; distribution assumed Gaussian pending Q-Q validation.
