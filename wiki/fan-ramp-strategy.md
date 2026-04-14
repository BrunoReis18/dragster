---
title: Fan Ramp Strategy
type: analysis
created: 2026-04-06
updated: 2026-04-06
sources: ["Group Chat That's All Fun & Games.md", CAR_SPEC.md]
tags: [fan, downforce, strategy, control, core-research]
---

# Fan Ramp Strategy

How and when to modulate the [[downforce-fan-system]] across the race phases.

## The Core Tradeoff

The fan provides downforce (good) but:
- Takes **~400 ms** to spin up from zero to max (measured unloaded)
- Under load (with suction against the ground), spin-up may be slower
- Too much downforce stresses the chassis — *"nao muito forte que parte o carro"*
- Fan draws up to 40A from its own battery — thermal/current limits apply

## Key Fact: Fan Can Be Pre-Spun Before the Race

**Confirmed**: the fan can be spun up to full RPM before the start signal. The rules only forbid communication and teleoperation — autonomous fan operation is legal. This eliminates the spin-up penalty entirely.

## Proposed Schedule (Revised)

| Phase | Time | Fan Command | Reason |
|---|---|---|---|
| `armed` | before race | **Ramp to 100%** | Full spin-up while waiting. No spin-up lag at launch |
| `wait_for_start` | before signal | **Hold 100%** | Full downforce already active when light goes |
| `launch` | 0 s | **Hold 100%** | Instant full traction from the start |
| `traction_limited_accel` | 0 to d_switch | **Hold 100%** | Sustained max downforce |
| `finish_approach` → `brake_to_stop` | d_switch to stop | **Hold 100%** | Maximum downforce for braking grip |
| `post_run` | after stop | **Ramp down to 0** | Shut off to save battery |

## Fan Spin-Up Model

The fan ESC (AR-40A) takes a standard servo-style PWM command (1000–2000 μs). The motor response to a step command is approximately first-order:

```
RPM(t) = RPM_target · (1 - e^(-t/τ))
```

Where τ ≈ 100-150 ms (estimated from the 400 ms to "max" observation — that's ~3τ).

Downforce is roughly proportional to RPM²:
```
F_fan(t) ∝ RPM(t)² = RPM_target² · (1 - e^(-t/τ))²
```

So downforce builds up slower than RPM. At t=τ (~120 ms): RPM is at 63% but downforce is at ~40%. At t=2τ (~240 ms): RPM at 86%, downforce at ~75%. At t=3τ (~360 ms): RPM at 95%, downforce at ~90%.

## Pre-Spin Strategy (Revised)

Since the fan **can be spun before the race**, the optimal strategy is simple: spin to 100% during the `armed` phase and hold it there. The ~400 ms spin-up delay is completely eliminated.

**Implication for control**: the speed profile calculator can now use **constant a_max and a_brake** — no need to model a time-varying traction limit during launch. The fan is already at full downforce when the light goes. This simplifies both the profile computation and the longitudinal controller.

**Consideration**: full fan suction while stationary means the car is pressed hard into the ground before the start. This is actually beneficial — it ensures the tires are fully loaded at the moment of launch. The only risk is if the suction is so strong it makes it hard to position the car during staging, but this is a mechanical concern, not a control one.

**Battery budget**: the 1300 mAh 4S LiPo must now sustain full-power fan operation during the entire wait period (up to 5 min in closed park per Rule II.7) plus the race. At 40A draw this would drain the battery in ~2 minutes. **The fan should only be spun up after staging, not during the full park period.** Spin-up should be triggered by the ARM switch, giving perhaps 30-60 s of pre-race operation.

## Fan Command Implementation

```c
// PWM to fan ESC on GPIO27
// ESC expects 1000-2000 μs pulse at 50 Hz

void set_fan_percent(float percent) {
    // percent: 0.0 to 1.0
    uint16_t pulse_us = 1000 + (uint16_t)(percent * 1000.0f);
    pwm_set_gpio_level(ESC_PWM_PIN, pulse_to_level(pulse_us));
}

// During race state machine (simplified — fan is 100% for all active states):
switch (state) {
    case ARMED:
    case WAIT_FOR_START:
    case LAUNCH:
    case TRACTION_ACCEL:
    case BRAKE:
        set_fan_percent(1.0f);
        break;
    case POST_RUN:
        set_fan_percent(0.0f);
        break;
}
```

Since the fan is at 100% throughout the race, the [[longitudinal-controller]] can use constant traction limits (a_max, a_brake) — no time-varying fan model needed. See [[tire-friction-model]] for how F_fan enters the traction budget.

## Open Questions

- **Exact spin-up curve under load** — need to measure with car on ground, creating actual suction
- **Structural stress limit** — at what fan % does the chassis show concerning deflection?
- **Battery life** — how many runs at full power before the 1300 mAh 4S is depleted?
- **ESC arming sequence** — AR-40A may require a specific arming pulse before accepting throttle commands

## Related Pages

- [[downforce-fan-system]] — hardware details
- [[speed-profile-calculator]] — fan affects available a_max and a_brake
- [[longitudinal-controller]] — adapts torque limits to fan state
- [[traction-control]] — fan changes the traction ceiling
- [[braking-controller]] — relies on fan being at max during braking
