---
title: VESC Communication
type: concept
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, comm_can.md]
tags: [vesc, uart, can, protocol, hardware]
---

# VESC Communication

How the Pico 2 W talks to the drive motors through the VESC ecosystem.

## Network Topology

```
Pico 2 W ──UART (GPIO4/5)──→ Master VESC (A50S V2.3c)
                                     │
                                     CAN bus
                                     │
                              Second VESC (A50S V2.3c)
```

The Pico only has one UART connection — to the master VESC. The master VESC forwards commands to the second VESC over CAN. This is a standard VESC feature.

## UART Protocol

VESC uses a packet-based protocol over UART:
- **Baud rate**: typically 115200 (can be configured higher)
- **Packet format**: `[start_byte] [length] [payload] [CRC16] [end_byte]`
- **Start bytes**: 0x02 (short packet, len < 256) or 0x03 (long packet)
- **End byte**: 0x03

### Key Commands (Pico → VESC)

| Command ID | Name | Payload | Use |
|---|---|---|---|
| 0x06 | `COMM_SET_CURRENT` | float32 (amps) | Sets motor current — for current-mode traction control |
| 0x07 | `COMM_SET_CURRENT_BRAKE` | float32 (amps) | Regenerative braking current |
| 0x08 | `COMM_SET_RPM` | int32 (eRPM) | **Recommended for speed-mode traction control** — VESC internal PID tracks target RPM |
| 0x05 | `COMM_SET_DUTY` | float32 (0-1) | Duty cycle (open-loop, not recommended) |
| 0x04 | `COMM_GET_VALUES` | none | Request telemetry |
| 0x22 | `COMM_FORWARD_CAN` | CAN_ID + sub-packet | Forward command to second VESC via CAN |

See [[vesc-can-protocol]] for the full CAN frame format, scaling factors, and all available commands including relative current and handbrake modes.

### Key Telemetry (VESC → Pico)

Response to `COMM_GET_VALUES`:

| Field | Type | Use |
|---|---|---|
| temp_fet | float16 | FET temperature monitoring |
| temp_motor | float16 | Motor temperature monitoring |
| avg_motor_current | float32 | Actual current being delivered |
| avg_input_current | float32 | Battery current draw |
| duty_cycle | float16 | Current duty cycle |
| rpm | int32 | Motor eRPM (electrical RPM) |
| v_in | float16 | Input voltage |
| amp_hours | float32 | Accumulated amp-hours |
| tachometer | int32 | Accumulated motor steps → distance |
| tachometer_abs | int32 | Absolute tachometer |

### Converting RPM to Wheel Speed

```
motor_rpm = eRPM / (pole_pairs)    // X3520 has 7 pole pairs → /7
wheel_rpm = motor_rpm              // direct drive, no gearing
v_wheel = wheel_rpm · π · d_wheel / 60
```

Or from tachometer:
```
distance_per_step = π · d_wheel / (pole_pairs · 6)   // 6 steps per electrical revolution
d_wheel_total = tachometer · distance_per_step
```

## CAN Forwarding

To send a command to the second VESC (e.g., CAN ID = 1):

```
COMM_FORWARD_CAN packet:
[0x22] [CAN_ID=1] [original command packet]
```

The master VESC receives this over UART and retransmits the inner packet over CAN to the target VESC.

### CAN Status Messages (more efficient than polling)

From [[vesc-can-protocol]]: the VESC can broadcast status messages automatically on the CAN bus at a configured rate. Enable in VESC Tool under **App Settings → General → CAN Status Messages Rate**. The most useful:

| Message | ID | Content | Recommended rate |
|---|---|---|---|
| STATUS | 9 | eRPM, current, duty | 100-500 Hz (slip ratio needs fast RPM) |
| STATUS_5 | 27 | Tachometer, voltage | 50 Hz (distance + battery) |
| STATUS_4 | 16 | Temps (FET, motor), input current | 10 Hz (monitoring) |

With CAN status enabled, the **second VESC broadcasts its own telemetry** — the master VESC receives it on the CAN bus and can forward it, or the Pico can receive it directly if on the bus. This eliminates the need to explicitly poll the second VESC via COMM_FORWARD_CAN for telemetry, freeing up bandwidth.

### Timeout

The VESC stops the motor if no command is received for **0.5 seconds** (configurable). A timeout brake current can be set (default = 0, releases motor). Commands must be sent at ≥ 50 Hz to prevent timeout. The 1 kHz control loop exceeds this easily.

## Timing Budget

At 115200 baud:
- A `COMM_SET_CURRENT` packet: ~8 bytes → ~0.7 ms
- A `COMM_GET_VALUES` response: ~70 bytes → ~6 ms
- Round-trip (command + response): ~7–10 ms

For two VESCs:
- Send current commands to both: ~2 ms (via CAN forward for second)
- Poll telemetry from both: ~15–20 ms

**Practical update rate**: ~50–100 Hz for full command + telemetry cycle.

Consider increasing baud rate to 230400 or 460800 for faster updates. Check VESC firmware support.

## Implementation Plan

```c
// Minimal VESC UART driver needed:
void vesc_send_current(float amps);          // to master
void vesc_send_current_brake(float amps);    // to master
void vesc_send_rpm(int32_t erpm);            // to master (speed mode)
void vesc_send_current_can(uint8_t id, float amps);     // to second via CAN
void vesc_send_current_brake_can(uint8_t id, float amps);
void vesc_send_rpm_can(uint8_t id, int32_t erpm);       // to second via CAN (speed mode)
void vesc_request_values(void);              // poll master telemetry
void vesc_request_values_can(uint8_t id);    // poll second via CAN
bool vesc_parse_response(VescTelemetry* out); // parse incoming data

typedef struct {
    float rpm_left;
    float rpm_right;
    float current_left;
    float current_right;
    float voltage;
    int32_t tach_left;
    int32_t tach_right;
    float temp_fet_left;
    float temp_fet_right;
} VescTelemetry;
```

## VESC Tool Access via Wi-Fi

Per FR-026: when Wi-Fi is enabled, the Pico should bridge TCP↔UART so that VESC Tool can connect wirelessly for configuration and monitoring. This is a development/tuning feature only — disabled during race.

## Open Items

- **OV-003**: Exact message set, forwarding strategy, and fault behavior still need definition
- **OV-013**: Network configuration needs to be documented
- **Baud rate**: test 230400+ for faster telemetry
- **Fault detection**: what happens if a VESC stops responding? Timeout → safe shutdown

## Related Pages

- [[vesc-can-protocol]] — full CAN frame format, scaling, status message encoding, C reference code
- [[recommended-control-architecture]] — uses COMM_SET_RPM for speed-mode traction control
- [[longitudinal-controller]] — current-mode alternative
- [[ekf-state-estimator]] — consumes RPM and tachometer data
- [[car-specification]] — VESC hardware specs
- [[pico-gpio-map]] — UART on GPIO4/5
- [[software-architecture]] — VESC TX on Core 1
