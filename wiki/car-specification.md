---
title: Car Specification
type: source
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md]
tags: [hardware, specification, reference]
---

# Car Specification

Summary of `raw/dragster-2026-main-main/CAR_SPEC.md` — the project's source-of-truth hardware document.

## Propulsion

| Component | Spec |
|---|---|
| Drive motors | 2× Sunnysky X3520 520KV |
| ESCs | 2× A50S V2.3c VESC (FOC mode) |
| Batteries | 2× dedicated 6S LiPo (one per motor) |
| Encoders | AS5047P on each motor (read by VESC) |
| Transmission | Direct drive to wheels |
| Drive type | Differential (no steering servo) |
| Tires | 20A polyurethane (PU) |
| Track surface | Lona PVC |

## Downforce Subsystem

| Component | Spec |
|---|---|
| Fan motor | BrotherHobby Avenger 2806.5 1300KV |
| ESC | AGF Athlon Run AR-40A (2-6S, with BEC) |
| Battery | CNHL 1300mAh 14.8V 4S LiPo (XT60) |
| Compressor wheel | TD04/TD04L, 43.2 × 56 mm |

Spin-up test: draws ~80A peak, 0 to max RPM in ~400 ms (unloaded). Had to limit to 40A to stay within ESC current limit.

## Compute and Sensors

| Component | Role |
|---|---|
| Raspberry Pi Pico 2 W | Main controller |
| BMI088 IMU | Slip detection, accel, yaw rate (I2C: GPIO6/7) |
| HM01B0 camera | Pre-race lane alignment (4-bit parallel: GPIO10-15) |
| Photodiode | Start-light detection (ADC0: GPIO26) |
| VESC telemetry | Distance, wheel speed, current, voltage, temps |

## GPIO Map

See [[pico-gpio-map]] for the full PCB pin mapping.

Key pins: UART TX/RX (GPIO4/5) to master VESC, ESC PWM (GPIO27) for fan, ARM switch (GPIO16), PARK button (GPIO17), 4-bit DIP (GPIO18-21).

## Open Validation Items

Critical unknowns that affect control design:
- **OV-001**: Final wheel diameter not specified
- **OV-002**: Wheelbase, track width, mass distribution not specified
- **OV-005**: Fan activation schedule not fixed
- **OV-007**: Direct-drive viability with X3520 on 6S needs validation against traction limits
- **OV-011**: Fan ESC update rate and BEC usage not finalized

## Related Pages

- [[overview]] — project summary
- [[downforce-fan-system]] — fan details
- [[competition-rules]] — dimensional and race constraints
- [[software-architecture]] — firmware modules
