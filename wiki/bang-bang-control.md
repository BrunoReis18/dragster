---
title: Bang-Bang Control
type: source
created: 2026-04-06
updated: 2026-04-06
sources: ["Bang–bang control - Wikipedia.md"]
tags: [control, optimal-control, theory]
---

# Bang-Bang Control

Summary of Wikipedia article on bang-bang control, clipped by the team as reference for the dragster's speed profile.

## Core Idea

A bang-bang controller switches abruptly between two extremes — no intermediate states. In optimal control, when control input is bounded between a lower and upper limit, and the optimal solution always stays at one extreme or the other, it's called a bang-bang solution.

## Why It's Relevant to the Dragster

Bang-bang controls are **optimal for minimum-time problems**. The classic example: a car starting at rest needs to reach a position in minimum time. The solution is:
1. Apply **maximum acceleration** until a unique switching point
2. Apply **maximum braking** to stop exactly at the target

This maps directly to the dragster race:
- Max torque from launch → braking point
- Max braking from braking point → finish + 0.5 m

The team (Tra la dier) identified this in the Discord chat: *"na pratica vai ser max acceleration até precisares de travar e depois max braking — bang-bang control"*

## Practical Complications

- **Oscillation** around setpoint if hysteresis gap is wrong
- **Sudden state transitions** cause mechanical stress
- For the dragster: the "switching point" (when to brake) is the critical parameter — computed from max accel, max decel, and distance remaining

## How It Applies Here

The bang-bang profile is the **theoretical baseline**. In practice, it's modified by:
- [[traction-control]] — can't actually apply "max" torque if wheels slip
- [[downforce-fan-system]] — changes the achievable max torque over time
- Weight transfer during braking — braking grip < launch grip
- Odometry uncertainty — need margin on braking distance

The precomputed speed profile is a bang-bang plan; the real-time controllers ([[control-strategy]]) track it while handling traction limits.

## Related Pages

- [[control-methods-comparison]] — detailed analysis of bang-bang as Method 1 (with math and numerical example)
- [[speed-profile-calculator]] — computes the bang-bang trajectory
- [[control-strategy]] — overall approach
- [[traction-control]] — real-world limits on bang-bang extremes
- [[mpcc-reference]] — more sophisticated alternative (not planned)
