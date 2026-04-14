---
title: Team Discord Chat — Key Discussions
type: source
created: 2026-04-06
updated: 2026-04-06
sources: ["Group Chat That's All Fun & Games.md", "Group Chat That's All Fun & Games 1.md"]
tags: [team, discussion, decisions, discord]
---

# Team Discord Chat — Key Discussions

Summary of team discussions from Discord (channel: dragster chat). Captured 2026-04-06.

## Control Strategy Discussion (main chat)

**Tra la dier** laid out the control approach for BournMTHN:

1. Find fan sweet spot percentage — not so strong it damages the car, not so weak there's no grip
2. Optimize the launch — limit torque (= current) via VESC software
3. Test multiple launches to find max torque without losing grip
4. Same for braking — but lower limits because mass shifts off wheels
5. Compute optimal trajectory: max acceleration → braking point → max braking = **bang-bang control**
6. Need a "calculator" that computes the accelerate-brake profile given constraints
7. **EKF state estimator needed regardless** of planning/control method
8. **Precomputed path FTW** — compute offline, execute online
9. MPC recommended everywhere, but NMPC is too complex for this use case
10. MPCC repo is "mt nice" (very nice) as reference but keep it simple

**Key quote**: *"ia para o mais simples ngl"* — go for the simplest approach.

## Fan Strategy Discussion (main chat)

**Tra la dier** to Ransses:
- During race, spin up fans progressively
- Start with just enough for good launch torque
- Increase during run so spin-up lag is reduced
- Have more braking force when decelerating
- *"Na minha cabeça isto parece-me ser o que vai ser ideal"*

## Mechanical Design Discussion (thread: Software Architecture)

**Tra la dier** and **Ransses** discussing fan housing:
- Snail (volute) housing design
- Skid plate at 5 mm from ground for suction
- Top plate for structural rigidity, pillars between
- Wheel-edge to wheel-edge: 230 mm
- Ransses concerned about structural rigidity: *"Estou apreensivo da estruturalidade da coisa"*
- Discussion about making car shorter by moving snail forward
- Fan suction center should ideally be slightly ahead of rear axle for weight distribution
- Cooling ducts through fan housing for motor cooling — needs section area consideration

## Fan Hardware Notes

- New shaft: "perfect", 0.5 mm gap
- Spin-up: 80A peak current, limited to 40A
- 0 to max RPM in 400 ms (unloaded)
- *"o power disto"* — the power of this thing is impressive/scary

## PCB Notes

- Tra la dier noticed a missing wire for IMU interrupt pin
- Needs patch wire, but PCB has ~4 spare pins available

## Related Pages

- [[overview]] — project context
- [[control-strategy]] — formalized version of the discussion
- [[downforce-fan-system]] — fan details
- [[traction-control]] — slip/torque management
