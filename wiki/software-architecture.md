---
title: Software Architecture
type: concept
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, assets, "dragster-2026-main-main/src/main.c"]
tags: [firmware, software, pico, architecture]
---

# Software Architecture

Firmware for the Raspberry Pi Pico 2 W, written in C using pico-sdk.

## Race State Machine

```
boot → self_test → pit_mode → park_mode → armed → wait_for_start
  → launch → traction_limited_accel → finish_approach → brake_to_stop → post_run
  (any state) → fault
```

## Dual-Core Architecture

### Core 0 — Hard Real-Time
- BMI088 interrupt handling and I2C reads
- Attitude update
- EKF prediction
- EKF odometry update when VESC data arrives

### Core 1 — Control and Housekeeping
- Launch slip controller
- Brake slip controller
- Yaw controller
- Race state machine
- VESC command TX
- Logger / USB debug

## Module Structure (planned)

1. **Hardware abstraction** — GPIO, I2C, SPI, UART, PWM, ADC drivers
2. **Sensor acquisition** — BMI088, HM01B0, photodiode, VESC comms
3. **State estimation** — [[ekf-state-estimator]]
4. **Race state machine** — phase transitions and sequencing
5. **Control** — launch, traction, yaw, braking, fan policy
6. **Telemetry and logging** — Wi-Fi (dev), RAM buffer (race), flash offload (post-run)
7. **Configuration** — externalized tuning parameters
8. **Diagnostics** — fault detection, watchdog, safe fallback

## Current Codebase Status

The existing repo (`raw/dragster-2026-main-main/`) is from the 2025 season with partial updates:
- Camera (HM01B0) driver: **working**
- BNO055 IMU driver: **legacy** — must be replaced with BMI088
- Wi-Fi telemetry streaming: **working**
- Pin definitions in `dragster.h`: **outdated** — don't match 2026 PCB schematic
- No VESC communication code yet
- No state machine, no control code, no EKF

## Communications Architecture

```
Pico 2 W ──UART (GPIO4/5)──→ Master VESC ──CAN──→ Second VESC
    │
    ├──PWM (GPIO27)──→ Fan ESC (AR-40A)
    ├──I2C (GPIO6/7)──→ BMI088 IMU
    ├──4-bit parallel (GPIO10-15)──→ HM01B0 Camera
    ├──ADC (GPIO26)──→ Photodiode
    └──Wi-Fi──→ Telemetry (dev mode only)
```

## Logging Strategy

- **During race**: buffer all telemetry to RAM (no flash writes — timing critical)
- **After stop**: offload RAM buffer to flash
- **After event**: export flash logs over Wi-Fi, then clear

## Key Software Requirements

- SW-003: Fuse wheel odometry + IMU into speed, distance, accel, slip
- SW-004: Launch control, traction control, heading trim, braking
- SW-005: Fan-control policy tied to launch/traction
- SW-010: Pin map must follow latest PCB schematic
- SW-011: No flash writes during race-critical states

## Related Pages

- [[control-strategy]] — what the software implements
- [[ekf-state-estimator]] — state estimation module
- [[firmware-codebase]] — current code state
- [[car-specification]] — hardware interfaces
- [[vesc-communication]] — UART protocol, CAN forwarding
- [[pico-gpio-map]] — pin assignments
