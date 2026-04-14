---
title: Firmware Codebase Status
type: source
created: 2026-04-06
updated: 2026-04-06
sources: [dragster-2026-main-main]
tags: [firmware, code, repository, status]
---

# Firmware Codebase Status

Current state of `raw/dragster-2026-main-main/` — the project's git repository.

## What Exists

### Working
- **HM01B0 camera driver** (`lib/PicoHM01B0/`) — 4-bit parallel interface, QVGA binning at 60 Hz
- **Wi-Fi telemetry** (`lib/wifi_stream/`) — TCP streaming on Pico 2 W
- **Build system** — CMake with pico-sdk, configured for Pico 2 W

### Legacy (needs replacement)
- **BNO055 IMU driver** (`lib/PicoBNO055/`) — wrong IMU; car uses BMI088
- **Pin definitions** (`src/dragster.h`) — from 2025 PCB, don't match 2026 schematic
  - Camera I2C on GPIO4/5 (should be GPIO8/9)
  - IMU on GPIO2/3 (should be GPIO6/7)
  - Several other conflicts

### Missing (needs to be written)
- BMI088 IMU driver (I2C on GPIO6/7)
- VESC UART communication (GPIO4/5)
- Fan ESC PWM control (GPIO27)
- Photodiode ADC reading (GPIO26)
- EKF state estimator
- Race state machine
- All control code (launch, traction, yaw, braking)
- Logging system (RAM buffer + flash offload)
- DIP switch and arm/park button reading

## main.c Structure

Currently minimal:
1. Init stdio
2. Overclock to 250 MHz (vreg voltage 11)
3. Init camera
4. Init BNO055 (legacy)
5. Optionally start Wi-Fi telemetry
6. Infinite loop (no-op)

## Security Note

`dragster.h` contains hardcoded Wi-Fi credentials (`WIFI_SSID`, `WIFI_PASSWORD`). Should be moved to a non-tracked config file per SW-009.

## Related Pages

- [[software-architecture]] — planned firmware structure
- [[pico-gpio-map]] — correct 2026 pin assignments
- [[car-specification]] — hardware interfaces the code must support
