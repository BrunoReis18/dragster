---
title: Weight Transfer Analysis
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets]
tags: [physics, weight-transfer, braking, traction, core-research]
---

# Weight Transfer Analysis

Weight transfer is why braking grip is lower than launch grip. It's the single most important asymmetry in the dragster's dynamics.

## The Physics

When the car accelerates or brakes, inertia creates a moment about the contact patch. This redistributes the normal force between front and rear axles.

### Free body diagram (longitudinal)

```
        F_fan (downward, at x_fan)
          ↓
    ┌─────●─────────────┐  → a (acceleration)
    │     CG            │
    └─┬─────────────┬───┘
      ↑ F_z_front   ↑ F_z_rear
      │             │
   front          rear (driven wheels)
   ◄──── l_f ─────►
   ◄──────── L ────────►
```

### Moment balance about front contact patch

```
F_z_rear · L = m·g·l_f + F_fan·x_fan + m·a·h_cg
```

Solving:
```
F_z_rear = (m·g·l_f + F_fan·x_fan) / L  +  m·a·h_cg / L
         = F_z_rear_static  +  F_transfer
```

### During acceleration (a > 0)

F_transfer is **positive** → rear wheels get **more** load → **more grip**

This is a stabilizing feedback loop for a rear-drive car:
1. More torque → more acceleration
2. More acceleration → weight shifts back
3. More weight on rear → more grip available
4. More grip → can sustain more torque

### During braking (a < 0)

F_transfer is **negative** → rear wheels get **less** load → **less grip**

This is a destabilizing feedback for rear-wheel braking:
1. More braking force → more deceleration
2. More deceleration → weight shifts forward
3. Less weight on rear → less grip available
4. Must reduce braking force to avoid lockup

## The Asymmetry — Quantified

From [[tire-friction-model]], the self-consistent solutions:

```
a_accel = μ · F_z_static / (m · (1 - μ·h/L))    ← denominator < 1, so accel is amplified
a_brake = μ · F_z_static / (m · (1 + μ·h/L))    ← denominator > 1, so braking is reduced
```

The ratio:
```
a_brake / a_accel = (1 - μ·h/L) / (1 + μ·h/L)
```

With μ=1.5, h=50mm, L=200mm:
```
a_brake / a_accel = (1 - 0.375) / (1 + 0.375) = 0.625 / 1.375 = 0.454
```

**Braking capability is only ~45% of acceleration capability.**

This means the car spends much more distance (and time) braking than accelerating. The speed profile is heavily asymmetric — see [[speed-profile-calculator]].

## Sensitivity Analysis

How does the ratio change with key parameters?

| μ | h (mm) | L (mm) | μ·h/L | brake/accel ratio |
|---|---|---|---|---|
| 1.0 | 50 | 200 | 0.25 | 0.60 |
| 1.5 | 50 | 200 | 0.375 | 0.45 |
| 2.0 | 50 | 200 | 0.50 | 0.33 |
| 1.5 | 30 | 200 | 0.225 | 0.63 |
| 1.5 | 50 | 250 | 0.30 | 0.54 |

**Key takeaways:**
- Higher μ (more grip) makes the asymmetry **worse** — the fan helps acceleration more than braking
- Lower CG helps braking proportionally more
- Longer wheelbase helps braking proportionally more

## Design Implications

1. **Fan ramp strategy matters for braking**: maximum fan downforce during braking adds normal force directly, partially compensating the weight transfer loss

2. **Braking point must be conservative**: if you miscalculate and brake too late, the recovery margin is small because braking grip is limited

3. **CG height should be minimized**: every mm of CG height costs braking performance disproportionately

4. **Consider front-biased fan placement**: placing the fan suction slightly ahead of the rear axle means more of its downforce acts on the front during braking, which helps overall stability even though it doesn't help rear wheel grip directly. But the fan is most useful on the rear wheels.

5. **Anti-lock braking behavior**: the brake slip controller must react quickly — if rear wheels lock during braking, there's no front wheels to save you. Locked rears also lose lateral stability.

## What Needs Measuring

| Parameter | Why It Matters |
|---|---|
| Actual CG height | Directly sets the weight transfer magnitude |
| Actual wheelbase | Same |
| Actual mass | Sets the inertial forces |
| CG longitudinal position | Sets static weight distribution |
| Fan position relative to axles | Sets how downforce distributes |

## Related Pages

- [[tire-friction-model]] — the force equations this feeds into
- [[speed-profile-calculator]] — computes trajectory given these asymmetric limits
- [[traction-control]] — real-time enforcement of these limits
- [[braking-controller]] — manages the braking phase
