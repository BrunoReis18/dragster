---
title: Pico GPIO Map (2026 PCB)
type: entity
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md]
tags: [hardware, gpio, pcb, pinout]
---

# Pico GPIO Map — 2026 PCB

Authoritative pin assignments from the 2026 PCB schematic (image-derived, per CAR_SPEC.md).

## Pin Assignments

| GPIO | Net | Function |
|---|---|---|
| 4 | UART_TX | Master VESC UART transmit |
| 5 | UART_RX | Master VESC UART receive |
| 6 | SDA_IMU | BMI088 I2C SDA |
| 7 | SCL_IMU | BMI088 I2C SCL |
| 8 | SDA_CAM | HM01B0 control I2C SDA |
| 9 | SCL_CAM | HM01B0 control I2C SCL |
| 10 | SD0_CAM | HM01B0 data bit 0 |
| 11 | SD1_CAM | HM01B0 data bit 1 |
| 12 | SD2_CAM | HM01B0 data bit 2 |
| 13 | SD3_CAM | HM01B0 data bit 3 |
| 14 | PCLK_CAM | HM01B0 pixel clock |
| 15 | VSYNC_CAM | HM01B0 vertical sync |
| 16 | ARM | Arm switch (active-low) |
| 17 | PARK | Park button (active-low) |
| 18 | DIP_4 | DIP switch bit 4 (active-low) |
| 19 | DIP_3 | DIP switch bit 3 (active-low) |
| 20 | DIP_2 | DIP switch bit 2 (active-low) |
| 21 | DIP_1 | DIP switch bit 1 (active-low) |
| 26 (ADC0) | LIGHT_SIGNAL | Photodiode analog input |
| 27 (ADC1) | ESC_PWM | Fan ESC PWM output |

## Unused GPIOs

GPIO 0, 1, 2, 3, 22, 28 (ADC2) — not connected on current schematic.

## Conflict with Current Code

The `dragster.h` in the repo has **wrong** pin assignments from the 2025 board:
- Camera I2C: code says GPIO4/5, should be GPIO8/9
- IMU: code says GPIO2/3, should be GPIO6/7
- Camera data: code says GPIO10-16, should be GPIO10-15
- Several other mismatches

**All pin definitions must be updated before any new development.**

## Open Validation

- OV-014: HM01B0 wiring — only VSYNC and PCLK shown; HSYNC/MCLK not exposed
- OV-015: Fan ESC middle servo pin unconnected — intentional?
- OV-016: Power path should be verified against original CAD

## Related Pages

- [[car-specification]] — full hardware context
- [[firmware-codebase]] — code that needs pin updates
- [[software-architecture]] — firmware using these pins
