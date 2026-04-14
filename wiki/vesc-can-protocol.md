---
title: VESC CAN Protocol Documentation
type: source
created: 2026-04-07
updated: 2026-04-07
sources: [comm_can.md]
tags: [vesc, can, protocol, hardware]
---

# VESC CAN Protocol Documentation

Summary of the official VESC CAN-bus communication documentation (`raw/comm_can.md`).

## CAN Modes

The VESC supports 4 CAN modes, configurable in VESC Tool under **App Settings → General → CAN Mode**:

| Mode | Description |
|---|---|
| **VESC** (default, recommended) | Standard VESC CAN-bus. Required for CAN forwarding and multi-VESC configuration |
| UAVCAN | Basic uavcan.equipment.esc implementation |
| Comm Bridge | Bridge CAN to commands, useful for debugging |
| Unused | Frames ignored except by custom scripts |

## Frame Format

All VESC CAN frames use **29-bit extended IDs**:

```
| B28-B16 (unused) | B15-B8 (Command ID) | B7-B0 (VESC ID) |
```

Each VESC only accepts commands addressed to its VESC ID (set in VESC Tool).

## Timeout

Default: motor stops if nothing received on CAN for **0.5 seconds**. Configurable in VESC Tool. A timeout brake current can be set (default = 0, which releases the motor). **Recommended: send commands at a fixed rate ≥ 50 Hz to prevent timeouts.**

## Simple Commands (Single CAN Frame)

All simple commands use 4 data bytes — a 32-bit big-endian signed integer with scaling.

| Command | ID | Scale | Unit | Range | Description |
|---|---|---|---|---|---|
| `CAN_PACKET_SET_DUTY` | 0 | 100000 | % / 100 | -1.0 to 1.0 | Duty cycle |
| `CAN_PACKET_SET_CURRENT` | 1 | 1000 | A | ±MOTOR_MAX | **Motor current (torque control)** |
| `CAN_PACKET_SET_CURRENT_BRAKE` | 2 | 1000 | A | ±MOTOR_MAX | **Braking current** |
| `CAN_PACKET_SET_RPM` | 3 | 1 | eRPM | ±MAX_RPM | **Speed control** |
| `CAN_PACKET_SET_POS` | 4 | 1000000 | Degrees | 0–360 | Position control |
| `CAN_PACKET_SET_CURRENT_REL` | 10 | 100000 | % / 100 | -1.0 to 1.0 | Relative current |
| `CAN_PACKET_SET_CURRENT_BRAKE_REL` | 11 | 100000 | % / 100 | -1.0 to 1.0 | Relative brake current |
| `CAN_PACKET_SET_CURRENT_HANDBRAKE` | 12 | 1000 | A | ±MOTOR_MAX | Handbrake |
| `CAN_PACKET_SET_CURRENT_HANDBRAKE_REL` | 13 | 100000 | % / 100 | -1.0 to 1.0 | Relative handbrake |

**Overflow handling**: values outside configured range are truncated to the limit. E.g., sending 60A brake when max is 50A → 50A is used.

### CAN_PACKET_SET_RPM — key for speed mode

The RPM command (ID 3) has **scale = 1** and takes an integer eRPM value. No fractional scaling. For the X3520 (7 pole pairs), mechanical RPM = eRPM / 7.

## Status Messages (VESC → Bus)

Enabled in VESC Tool under **App Settings → General → CAN Status Messages Rate**. Two rates available (for prioritizing important data). Six message types:

| Message | ID | Content |
|---|---|---|
| `CAN_PACKET_STATUS` | 9 | **eRPM** (B0-B3, scale 1), **Current** (B4-B5, scale 10), **Duty** (B6-B7, scale 1000) |
| `CAN_PACKET_STATUS_2` | 14 | Ah used (scale 10000), Ah charged (scale 10000) |
| `CAN_PACKET_STATUS_3` | 15 | Wh used (scale 10000), Wh charged (scale 10000) |
| `CAN_PACKET_STATUS_4` | 16 | **Temp FET** (scale 10), **Temp Motor** (scale 10), **Current In** (scale 10), PID Pos (scale 50) |
| `CAN_PACKET_STATUS_5` | 27 | **Tachometer** (B0-B3, scale 6, unit: EREV), **Voltage In** (B4-B5, scale 10) |
| `CAN_PACKET_STATUS_6` | 58 | ADC1-3 (scale 1000), PPM (scale 1000) |

### Most useful for the dragster

- **STATUS (ID 9)**: eRPM + actual current → slip ratio calculation + torque monitoring. Enable at high rate (100-500 Hz)
- **STATUS_5 (ID 27)**: tachometer → distance estimation, voltage → battery monitoring. Can run at lower rate (50 Hz)
- **STATUS_4 (ID 16)**: temperature monitoring. Low rate (10 Hz) is fine

## C Reference Code

The source includes complete C helper functions for encoding commands:
- `comm_can_set_current(id, amps)` — scale 1000, 4 bytes
- `comm_can_set_current_brake(id, amps)` — scale 1000, 4 bytes
- `comm_can_set_rpm(id, rpm)` — scale 1, 4 bytes (integer eRPM)
- `comm_can_set_current_off_delay(id, amps, delay)` — 6 bytes, keeps controller alive below min current
- `comm_can_set_current_rel(id, frac)` — scale 100000, relative to max

All use `can_transmit_eid()` with the extended ID encoding: `controller_id | (command_id << 8)`.

## Key Insights for the Dragster

1. **CAN commands go directly to the second VESC** — the Pico talks UART to the master, but the second VESC receives CAN frames. The CAN protocol documented here is what the second VESC actually receives.

2. **RPM command is integer eRPM** (scale = 1) — no fractional RPM. For the X3520 at peak speed (~17 m/s, wheel radius 26.25 mm): ω ≈ 647 rad/s → mechanical RPM ≈ 6180 → eRPM ≈ 43,260. Integer precision is more than adequate.

3. **Status messages are broadcast** — once enabled, each VESC periodically broadcasts its status on the CAN bus. The master VESC can receive the second VESC's status without explicit polling. This is more efficient than UART request-response.

4. **Timeout at 0.5 s** — must send commands at ≥ 50 Hz or the motor stops. The 1 kHz control loop satisfies this easily, but if communication stalls (code crash, UART error), the VESC will safely stop the motor within 0.5 s.

5. **Out-of-range values are truncated** — the VESC won't execute dangerous commands beyond configured limits. This is the hardware safety net for the [[recommended-control-architecture]].

## Related Pages

- [[vesc-communication]] — full VESC communication architecture (UART + CAN topology, timing)
- [[recommended-control-architecture]] — uses COMM_SET_RPM for speed-mode traction control
- [[car-specification]] — VESC A50S V2.3c hardware specs
- [[pico-gpio-map]] — UART on GPIO4/5
