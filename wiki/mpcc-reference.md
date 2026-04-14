---
title: MPCC Reference — Model Predictive Contouring Controller
type: source
created: 2026-04-06
updated: 2026-04-06
sources: [MPCC-master, 1711.07300v1.pdf]
tags: [mpc, mpcc, reference, control, racing]
---

# MPCC Reference

The MPCC (Model Predictive Contouring Controller) repo from ETH Zurich's Automatic Control Lab. Saved as reference material — **team consensus is that full MPCC is overkill for a straight 10 m sprint**.

## What MPCC Does

A model predictive path-following controller for autonomous racing (1:43 scale RC cars):
- Augments vehicle dynamics with a progress state θ along a reference path
- Penalizes **contouring error** (lateral) and **lag error** (longitudinal)
- Maximizes progress along path → drives as fast as possible
- Enforces track constraints to stay in lane
- Uses bicycle model with nonlinear Pacejka tire models
- Solves as a time-varying QP (linearized at each step)

## Why It Was Investigated

- BournMTHN was researching control methods: *"em todo lado recomendam mpc"*
- MPCC handles 2D path following, obstacle avoidance, and optimal racing lines
- The repo has both C++ and Matlab implementations

## Why It's Not Being Used

From Tra la dier:
- *"ia para o mais simples"* — go for the simplest approach
- The dragster runs a straight line — no turns, no racing line optimization needed
- A 1D speed profile + yaw stabilizer achieves the same goal with far less complexity
- NMPC (nonlinear MPC) would be especially complex: *"Bit of a bitch to model ngl"*

## What's Still Useful From It

- The **tire model** concepts (Pacejka) could inform traction limit modeling
- The **QP solver approach** (hpipm) is relevant if a longitudinal MPC is implemented
- The **cost function structure** (progress maximization + constraint satisfaction) is the right mental model
- Paper: "Optimization-based autonomous racing of 1:43 scale RC cars" (Liniger et al., 2015)

## Repo Contents

- `C++/` — full C++ implementation with hpipm solver
- `Matlab/` — Matlab implementation with multiple solver backends
- `Images/` — formulation diagrams

## Related Pages

- [[control-strategy]] — the simpler approach actually being implemented
- [[bang-bang-control]] — the baseline control profile
