---
title: Traction Control
type: concept
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", assets]
tags: [traction, slip, control, launch, braking, core-research]
---

# Traction Control

Traction control is what makes or breaks the dragster's performance. The car has enormous torque from the X3520 motors on 6S — far more than the tires can handle without downforce. The control system must modulate torque to maximize acceleration without spinning wheels.

## The Traction Problem

- **20A PU tires on lona PVC** — the friction coefficient μ is estimated at 1.5–2.0 (with downforce)
- **Direct drive** — no gearbox to absorb torque spikes
- **Differential drive** — left/right torque imbalance causes yaw, not just slip
- **Weight transfer during braking** — weight shifts forward, reducing rear tire normal force → less braking grip than launch grip

From Discord: *"vamos precisar do teu downforce todo para esta merda nao puxar cavalo"* (we'll need all your downforce so this thing doesn't wheelie/lose grip)

## Slip Detection

Uses the slip ratio λ from the [[ekf-state-estimator]] (formula and implementation in [[ekf-design-detail]]):
- λ > threshold → wheels spinning faster than car (acceleration slip)
- λ < -threshold → wheels locked/slower than car (braking slip)

## Control Approach

### Launch Slip Controller (Core 1)
- **Primary actuator**: VESC current limit
- Set max drive current per motor
- If slip detected → reduce current limit
- If grip recovered → ramp current back up
- VESC FOC mode allows direct current (torque) control

### Brake Slip Controller (Core 1)
- Same principle but for regenerative braking
- **Lower limit than launch** — braking forces pull weight off drive wheels
- From Discord: *"a travagem vai ser basicamente same shit mas um pouco menos pq a massa vai querer sair das rodas quando travas"*

### Yaw Controller (Core 1)
- If car yaws left → increase right motor torque / decrease left
- Simple proportional or PD controller on yaw rate from IMU
- Keeps car straight in the 30 cm lane

## Fan Integration

The [[downforce-fan-system]] directly affects traction limits:
- More downforce → higher normal force → higher friction force → more torque before slip
- Fan strategy must be coordinated with torque limits
- Fan ramp-up during run progressively raises the traction ceiling

## Calibration Process

1. Set fan to test percentage
2. Incrementally increase launch current until slip is detected
3. Record max current for that fan setting
4. Repeat for braking (expect ~20-30% lower limits)
5. Find optimal fan ramp schedule across the run
6. All tuning on actual lona PVC surface

## Functional Requirements

- FR-015: Estimate wheel slip using IMU + drivetrain telemetry
- FR-016: Modulate drive torque to reduce excessive slip
- FR-017: Compensate left/right traction imbalance
- FR-018: Fan controllable as part of traction strategy
- FR-024: Tune for 20A PU on lona PVC

## Related Pages

- [[control-strategy]] — overall control architecture
- [[ekf-state-estimator]] — provides slip estimate
- [[downforce-fan-system]] — changes traction limits
- [[bang-bang-control]] — theoretical optimum that traction limits constrain
- [[car-specification]] — motor and tire specs
