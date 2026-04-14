---
title: Dragster 2026 — Project Overview
type: synthesis
created: 2026-04-06
updated: 2026-04-06
sources: [CAR_SPEC.md, "Group Chat That's All Fun & Games.md", "Group Chat That's All Fun & Games 1.md"]
tags: [overview, dragster, robo-dragster]
---

# Dragster 2026 — Project Overview

## What is this?

An autonomous RC-scale dragster built to compete in the **Robo Dragster 2026** competition. The race is simple: launch from a light signal, run a straight ~10 m track as fast as possible, stay in lane, and brake to a stop within 0.5 m of the finish line.

## The Big Innovation This Year

A **vacuum-fan downforce system** mounted in the center of the car. A turbo compressor wheel (TD04/TD04L) driven by a BrotherHobby Avenger 2806.5 1300KV motor creates suction underneath the car, pressing the drive tires into the track surface for dramatically improved traction. This is the team's key differentiator for 2026.

## Vehicle Architecture Summary

- **Drive**: Differential drive — two Sunnysky X3520 520KV motors, direct-drive to rear wheels, one VESC (A50S V2.3c) per motor
- **Tires**: 20A polyurethane on lona PVC track surface
- **Downforce**: Centrifugal fan with TD04/TD04L compressor wheel, BrotherHobby 2806.5 1300KV motor, AGF AR-40A ESC, dedicated 4S LiPo
- **Compute**: Raspberry Pi Pico 2 W
- **Sensors**: BMI088 IMU, HM01B0 camera, photodiode (start detect), AS5047P encoders (via VESC)
- **Comms**: Pico UART → master VESC → CAN → second VESC; Wi-Fi telemetry (dev only, disabled during race)

## Team Members (from Discord)

- **Tra la dier** — team lead / software architecture / electronics; designed the overall control strategy and PCB
- **Ransses** — mechanical design, fan housing / snail design, structural concerns
- **BournMTHN (Bourn)** — analysis, research into control methods (MPC, path planning)
- **Jorge** — fan subsystem (referenced as "a ventoinha do Jorge")

## Key Constraints (from rules)

- Max dimensions: 300 mm L × 250 mm W × 200 mm H
- Must be fully autonomous — no remote control during race
- Start from light signal (white LED semaphore)
- Stay in 30 cm wide lane (black boundary strips)
- +1 point for stopping within 0.5 m of finish; +0.5 for within 1.0 m
- No battery changes or repairs between rounds (5 min park rule)

## Control Strategy Direction

Precomputed [[bang-bang-control|bang-bang]] speed profile tracked by a feedforward + PI + slip limiter controller, with a lightweight yaw stabilizer for lane keeping and an EKF fusing IMU + wheel odometry. Fan is pre-spun to 100% before the start, giving constant traction limits throughout the race. Full MPC/path planning considered overkill for a straight 10 m sprint.

See [[control-deep-dive]] for the complete control system with math and implementation details, and [[control-methods-comparison]] for why this approach was chosen.

## Related Pages

- [[car-specification]] — full hardware spec
- [[competition-rules]] — rule-derived constraints
- [[downforce-fan-system]] — the fan innovation
- [[control-strategy]] — control architecture and approach
- [[control-deep-dive]] — complete control system analysis with math and controller designs
- [[control-methods-comparison]] — why FF+PI+Slip was chosen over MPC/MPCC
- [[software-architecture]] — firmware structure
- [[ekf-state-estimator]] — state estimation approach
- [[bang-bang-control]] — optimal control baseline
- [[mpcc-reference]] — MPCC repo as reference material
- [[firmware-codebase]] — current state of the git repo
