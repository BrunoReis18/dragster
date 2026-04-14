---
title: Downforce Fan System
type: entity
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", "Group Chat That's All Fun & Games 1.md"]
tags: [fan, downforce, traction, innovation, hardware]
---

# Downforce Fan System

The team's key innovation for 2026. A centrifugal fan creates a vacuum underneath the car, increasing tire normal force for better traction on the lona PVC surface.

## Hardware

See [[car-specification]] for the full component table. Key specs: BrotherHobby Avenger 2806.5 1300KV motor, TD04/TD04L compressor wheel (43.2 × 56 mm), AGF AR-40A ESC on dedicated 4S LiPo, PWM controlled from Pico GPIO27.

## Mechanical Design

From Discord discussions and CAD images:
- **Snail housing**: scroll/volute housing for the compressor wheel (designed by Ransses)
- **Skid plate**: bottom plate ~5 mm from ground, creates sealed suction area
- **Struts/pillars**: connect skid plate to top structural plate; height adjustable to tune ground clearance
- **Placement**: center of car, ideally with suction center slightly ahead of rear axle for optimal weight transfer
- Wheel-edge to wheel-edge span: ~230 mm
- Discussion of adding cooling ducts through the fan housing to cool drive motors

## Performance Data

- **Spin-up**: 0 to max RPM in ~400 ms (unloaded)
- **Peak current**: ~80A during spin-up (limited to 40A in ESC config)
- **Estimated downforce**: 30–55 N range (from analysis screenshot — matched to 52.5 mm wheels with μ ≈ 1.5–2.0)
- **Shaft clearance**: 0.5 mm gap (after new shaft revision)

## Fan Strategy

**Confirmed**: fan can be pre-spun to 100% before the start signal. The current strategy is to hold 100% throughout the race — no ramp-up needed. See [[fan-ramp-strategy]] for the full schedule, battery budget concerns, and implementation code.

Key concern: too much downforce could mechanically stress the car (*"nao muito forte que parte o carro com o downforce"*).

## Open Questions

- **OV-005**: Exact fan activation schedule not fixed
- **OV-011**: ESC update rate and BEC usage policy not finalized
- **OV-012**: Aerodynamic efficiency, balance, containment, and durability need experimental validation
- Sweet spot percentage — balancing grip vs structural stress

## Related Pages

- [[overview]] — project context
- [[car-specification]] — full hardware spec
- [[control-strategy]] — how fan integrates with launch/brake control
- [[fan-ramp-strategy]] — fan schedule across race phases
- [[traction-control]] — slip detection and torque modulation
