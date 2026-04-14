---
title: Tire Friction Model
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", assets]
tags: [friction, traction, tires, physics, core-research]
---

# Tire Friction Model

The foundation of every control decision. How much force can the tires put into the ground?

## Basic Traction Force

The maximum longitudinal force a tire can deliver before slipping:

```
F_x_max = μ · F_z
```

Where:
- **μ** = friction coefficient between 20A PU and lona PVC
- **F_z** = normal force on the tire (gravity + downforce)

## Normal Force Budget

The normal force on the **rear (driven) wheels** comes from three sources:

```
F_z_rear = F_gravity_rear + F_fan_rear ± F_weight_transfer
```

### Static gravity component

```
F_gravity_rear = m · g · (l_f / L)
```

Where `l_f` is the horizontal distance from front axle to CG, and `L` is the wheelbase. Since the motors, batteries, and most mass are near the rear, the CG is biased rearward — estimated ~60% of weight on rear wheels.

### Fan downforce component

```
F_fan_rear = F_fan · (d_fan_to_front / L)
```

The fan is positioned centrally, slightly ahead of the rear axle. Its downforce distributes between front and rear axles based on its longitudinal position. From analysis screenshots, estimated **30–55 N** of total downforce at full RPM.

### Weight transfer (dynamic)

During acceleration, weight transfers to rear (more grip). During braking, weight transfers to front (less rear grip). This is the key asymmetry — see [[weight-transfer-analysis]] for the full derivation, free-body diagram, and sensitivity analysis.

## Friction Coefficient μ

For 20A polyurethane on lona PVC:
- Estimated range: **μ ≈ 1.5–2.0** (from team analysis, with downforce)
- This is high — soft polyurethane on PVC has excellent grip
- μ may vary with:
  - Normal force (higher force can reduce μ slightly)
  - Temperature (PU softens when warm)
  - Surface contamination (dust, seams, wrinkles on lona PVC — see OV-010)
  - Slip ratio (peak μ at small slip, drops at high slip)

## Slip Ratio

The ratio of tire slip to vehicle speed:

**During acceleration (drive slip):**
```
λ = (r·ω_wheel - v) / max(|v|, ε)
```

**During braking (brake slip):**
```
λ = (r·ω_wheel - v) / max(|r·ω_wheel|, ε)
```

Where:
- `r` = wheel radius
- `ω_wheel` = wheel angular velocity (from VESC encoder)
- `v` = vehicle speed (from [[ekf-state-estimator]])
- `ε` = small constant to avoid division by zero at standstill

### Simplified tire curve

For initial design, a simplified Pacejka-like relationship:

```
μ(λ) = μ_peak · sin(C · arctan(B · λ))
```

But for a dragster on a straight line, a simpler model works:
- **|λ| < λ_threshold**: grip is good, tires in linear region
- **|λ| > λ_threshold**: wheels are slipping, reduce torque

Typical λ_threshold ≈ 0.05–0.15 depending on surface.

## Putting It Together — Max Acceleration

Solving for max acceleration with weight transfer feedback:

```
a_max = μ · F_z_rear / m
      = μ · (F_gravity_rear + F_fan_rear + m·a·h/L) / m
```

Rearranging (since `a` appears on both sides):

```
a_max = μ · (F_gravity_rear + F_fan_rear) / (m · (1 - μ·h/L))
```

The term `(1 - μ·h/L)` captures the beneficial feedback during acceleration: more acceleration → more weight on rear → more grip → even more acceleration.

**Warning**: if `μ·h/L ≥ 1`, the car would flip backward (wheelie). With μ=1.5, h=50mm, L=200mm: μ·h/L = 0.375 — safe, but not negligible.

## Max Braking (Rear-Wheel Only)

```
a_brake = μ · (F_gravity_rear + F_fan_rear) / (m · (1 + μ·h/L))
```

The `(1 + μ·h/L)` term captures the detrimental feedback: more braking → less weight on rear → less grip → reduced braking capability.

**Key insight**: `a_brake` is always less than `a_max` for rear-wheel drive/brake. This asymmetry is critical for the speed profile.

## Numerical Estimates (placeholder values)

Using estimated parameters (must be measured):

| Parameter | Estimate | Source |
|---|---|---|
| m | 1.5 kg | estimate |
| g | 9.81 m/s² | |
| r (wheel radius) | 26.25 mm | from 52.5 mm wheel suggestion |
| L (wheelbase) | 200 mm | estimate from CAD |
| h_cg | 50 mm | estimate |
| l_f (front axle to CG) | 120 mm | ~60% rear bias |
| μ | 1.5 | conservative estimate |
| F_fan | 40 N | mid-range estimate |

**Static rear normal force:**
```
F_z_rear = 1.5·9.81·(0.12/0.20) + 40·(0.10/0.20)
         = 8.83 + 20.0 = 28.83 N
```

**Max acceleration:** `46.1 m/s²` (4.7g)
**Max braking:** `21.0 m/s²` (2.1g)
**Ratio:** braking is ~46% of acceleration

Without fan (F_fan = 0):
**Max acceleration:** `14.1 m/s²` (1.4g)
**Max braking:** `6.4 m/s²` (0.65g)

**The fan roughly triples available traction.** This is why it's the key innovation.

## Related Pages

- [[weight-transfer-analysis]] — detailed weight transfer math
- [[speed-profile-calculator]] — uses these limits to compute optimal trajectory
- [[traction-control]] — real-time controller that enforces these limits
- [[ekf-state-estimator]] — provides the v̂ estimate for slip calculation
- [[downforce-fan-system]] — the F_fan source
