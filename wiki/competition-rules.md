---
title: Competition Rules — Robo Dragster 2026
type: source
created: 2026-04-06
updated: 2026-04-06
sources: ["Regras da competicao Robo D ragster_v2026.Final_SPR.pdf", CAR_SPEC.md]
tags: [rules, constraints, competition]
---

# Competition Rules — Robo Dragster 2026

Extracted from rules PDF (v2026.F) and CAR_SPEC.md rule-derived constraints.

## Robot Constraints

- **Dimensions**: max 300 mm L × 250 mm W × 200 mm H
- Height exception: start-light sensor may exceed 200 mm
- Must be electric and fully autonomous
- No communication/teleoperation during official runs
- Judges may request electrical diagram, component list, and source code
- Identical robots between teams are forbidden

## Race Format

- **Track**: ~10 m straight, rigid flat ground (lona PVC)
- **Lanes**: 2 parallel lanes, each ~30 cm wide
- **Markings**: black strips ~20 mm wide (boundaries, center line, finish)
- **Start**: white light from 4-LED semaphore mounted under gantry
- **Staging**: robots in closed park ≥5 min before each round; no repairs/battery changes allowed

## Scoring

- Run timed from semaphore to front-most part crossing finish (excluding sensor)
- **Lane departure = 0 points** (wheel or chassis fully crosses boundary)
- **+1 point**: autonomous stop within 0.5 m after finish
- **+0.5 point**: autonomous stop within 1.0 m after finish
- **0 points**: touching robot after start command or false start

## Braking Zone

- Up to 2 m of clear area after finish
- Collision protection not guaranteed — design for impact possibility

## Grand Challenge (Optional)

- Start 1 m to the side of lane boundary
- Must autonomously enter lane between 4–6 m from start line
- Only traversal time matters (stop distance not scored)

## Control Design Implications

1. **Start detection must be ultra-low-latency** — photodiode is the right choice
2. **Lane keeping is pass/fail** — any departure = disqualification, not just a penalty
3. **Braking precision matters** — 0.5 m stop is worth a full extra point
4. **No mid-round fixes** — firmware must be robust; no second chances between rounds
5. **Odometry calibration** is critical — track is "approximately" 10 m, not exact

## Related Pages

- [[overview]] — project summary
- [[car-specification]] — hardware that must comply
- [[control-strategy]] — how rules shape control decisions
