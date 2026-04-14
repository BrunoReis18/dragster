---
title: Wiki Index
type: synthesis
created: 2026-04-06
updated: 2026-04-06
---

# Index

A catalog of every page in this wiki. Read this first to navigate.

## Syntheses

- [[overview]] — Dragster 2026 project overview: team, vehicle, strategy, innovation
- [[control-deep-dive]] — **Complete control system architecture** — the master page for all control topics

## Sources

- [[car-specification]] — full hardware spec from CAR_SPEC.md
- `strategy-decision-matrix.csv` — Excel-ready decision spreadsheet (companion to [[strategy-decision-matrix]])
- [[competition-rules]] — Robo Dragster 2026 rule-derived constraints
- [[bang-bang-control]] — Wikipedia article on bang-bang optimal control
- [[mpcc-reference]] — ETH Zurich MPCC repo (reference, not planned for use)
- [[vesc-can-protocol]] — official VESC CAN protocol: frame format, commands, status messages, C code
- [[firmware-codebase]] — current state of the git repository
- [[team-discord-chat]] — key decisions from team Discord discussions

## Entities

- [[downforce-fan-system]] — the vacuum fan innovation (hardware, strategy, open questions)
- [[pico-gpio-map]] — 2026 PCB pin assignments for Pico 2 W
- [[vesc-communication]] — UART protocol, CAN forwarding, telemetry fields

## Concepts

- [[control-strategy]] — overall control architecture (high-level)
- [[ekf-state-estimator]] — EKF concept overview
- [[traction-control]] — slip detection, torque modulation, fan coordination
- [[software-architecture]] — firmware modules, dual-core split, state machine

## Analyses (Control Architecture)

- [[recommended-control-architecture]] — **Recommended approach**: per-wheel slip PI + yaw PD + adaptive d_switch. Written as a self-contained guide from concepts to code.
- [[strategy-decision-matrix]] — all-out vs. brake-for-bonus picker driven by measured past-run stats; companion CSV for Excel

## Analyses (Control Deep Dive)

- [[tire-friction-model]] — F=μN from first principles, traction force budget, numerical estimates
- [[weight-transfer-analysis]] — why braking grip < launch grip, sensitivity analysis
- [[speed-profile-calculator]] — optimal bang-bang trajectory with computed switching point
- [[longitudinal-controller]] — feedforward + PI + slip limiter design
- [[yaw-controller]] — PD on yaw rate, differential torque, lane keeping
- [[braking-controller]] — braking trigger, ABS logic, stop detection, precision analysis
- [[fan-ramp-strategy]] — fan schedule across race phases, spin-up model
- [[ekf-design-detail]] — state vector, process/measurement models, adaptive-R, implementation code

## Comparisons

- [[control-methods-comparison]] — Bang-bang vs PID vs FF+PI+Slip vs MPC vs MPCC vs NMPC — full analysis with math, compute costs, and recommendation
- [[linear-mpc-implementation]] — Step-by-step 1D MPC implementation guide: QP formulation, solver, C code, tuning, testing
