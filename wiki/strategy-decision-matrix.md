---
title: Strategy Decision Matrix
type: analysis
created: 2026-04-14
updated: 2026-04-14
sources: [CAR_SPEC.md, Regras da competicao Robo Dragster_v2026.Final_SPR.pdf]
tags: [strategy, decision, scoring, bonus, race-day, analysis]
---

# Strategy Decision Matrix

Framework for deciding **all-out** vs. **brake for stop bonus** using measured past-run statistics. Companion spreadsheet: [`strategy-decision-matrix.csv`](strategy-decision-matrix.csv).

## The decision

Every run, pick one:
- **All-out** — no braking command after finish detection. Fastest `t_finish`, zero stop bonus, probable crash.
- **Brake for bonus** — trigger braking at a precomputed `d_switch` to target an aim point `D_aim`. Slower but earns +1 or +0.5 pts.

Scoring (see [[competition-rules]]):
- `+1.0 pt` if stop ∈ [10.0, 10.5] m
- `+0.5 pt` if stop ∈ (10.5, 11.0] m
- Lane departure = 0 overall

## Inputs from past runs

After each run, log:
1. **Stop position** (m, from start line) — requires post-run distance measurement
2. **Lane departure** (bool) — wheel or chassis fully across boundary
3. **Aim point used** (D_aim) — so residuals = actual − aim can be pooled across configs

Compute two summary stats from the residuals `r_i = stop_pos_i − D_aim_i`:
- `past_mu = mean(r_i)` — systematic bias (calibration offset, brake-onset lag)
- `past_sigma = stdev(r_i)` — run-to-run noise (surface, temperature, EKF jitter)

Track `p_depart_allout` and `p_depart_brake` separately — lane-keeping stress is very different at 30 m/s vs 5 m/s.

## The model

Stop position is modeled as `stop_pos ~ N(D_aim + past_mu, past_sigma²)`.

For each strategy row with aim `D_aim`:

| Quantity | Formula |
|---|---|
| `d_switch` | `D_aim · a_brake / (a_max + a_brake)` |
| `v_peak` | `sqrt(2 · D_aim · a_max · a_brake / (a_max + a_brake))` |
| `v_finish` | `sqrt(v_peak² − 2·a_brake·(D_track − d_switch))` |
| `t_finish` | `v_peak/a_max + (v_peak − v_finish)/a_brake` |
| `P(+1)` | `Φ((10.5 − μ)/σ) − Φ((10.0 − μ)/σ)` where μ = D_aim + past_mu |
| `P(+0.5)` | `Φ((11.0 − μ)/σ) − Φ((10.5 − μ)/σ)` |
| `P(DNF)` | `Φ((10.0 − μ)/σ)` |
| `E[bonus]` | `(1 − p_depart_brake) · (1·P(+1) + 0.5·P(+0.5))` |

For **All-out**: `t_finish = sqrt(2·D_track/a_max) ≈ 0.66 s`, `E[bonus] = 0`.

## Decision rule

1. Rank rows by `E[bonus]` (descending).
2. Within 0.05 pt of the top row, break ties by lowest `t_finish`.
3. **Veto**: if the best `E[bonus] < 0.3` AND opponent is unlikely to score either, go All-out — time wins when nobody scores.
4. **DNF safety**: reject any row where `P(DNF) > 0.10` unless you are several points behind in the bracket.

## Reference: worked example

Assumes `a_max = 46.1`, `a_brake = 21.0`, `D_track = 10.0`, `past_mu = 0`, `p_depart_brake = 0.05`.

### Low noise: `past_sigma = 0.15 m` (well-calibrated setup)

| Strategy | D_aim | t_finish (s) | P(+1) | P(+0.5) | P(DNF) | E[bonus] |
|---|---:|---:|---:|---:|---:|---:|
| All-out | — | **0.66** | 0 | 0 | 0 | 0.00 |
| Aim 10.25 | 10.25 | 1.04 | 0.90 | 0.05 | 0.05 | **0.88** |
| Aim 10.30 | 10.30 | 1.03 | 0.89 | 0.09 | 0.02 | **0.88** |
| Aim 10.50 | 10.50 | 0.99 | 0.50 | 0.50 | 0.00 | 0.71 |
| Aim 10.75 | 10.75 | 0.95 | 0.05 | 0.90 | 0.00 | 0.47 |

→ **Pick Aim 10.30.** Same E[bonus] as 10.25 but DNF risk drops from 5% to 2%.

### Medium noise: `past_sigma = 0.30 m` (early calibration, limited data)

| Strategy | D_aim | t_finish (s) | P(+1) | P(+0.5) | P(DNF) | E[bonus] |
|---|---:|---:|---:|---:|---:|---:|
| All-out | — | **0.66** | 0 | 0 | 0 | 0.00 |
| Aim 10.30 | 10.30 | 1.03 | 0.55 | 0.23 | 0.16 | **0.63** |
| Aim 10.50 | 10.50 | 0.99 | 0.45 | 0.45 | 0.05 | 0.64 |
| Aim 10.75 | 10.75 | 0.95 | 0.20 | 0.60 | 0.01 | 0.47 |

→ **Pick Aim 10.50** (slightly better E[bonus], much safer DNF, and 40 ms faster). The `P(DNF)=16%` on 10.30 is disqualifying by the safety rule.

### High noise: `past_sigma = 0.50 m` (new track, untested setup)

| Strategy | D_aim | t_finish (s) | P(+1) | P(+0.5) | P(DNF) | E[bonus] |
|---|---:|---:|---:|---:|---:|---:|
| All-out | — | **0.66** | 0 | 0 | 0 | 0.00 |
| Aim 10.50 | 10.50 | 0.99 | 0.32 | 0.32 | 0.16 | 0.45 |
| Aim 10.75 | 10.75 | 0.95 | 0.24 | 0.33 | 0.07 | 0.38 |

→ **Consider All-out or Aim 10.75.** With σ this high, the expected bonus is under 0.5 regardless. If your opponent has similar σ, time wins. The brake strategies are also at or near the DNF veto.

## How noise should drive the choice

- `σ ≤ 0.15 m` → aim inside +1 zone, slight bias toward 10.30 to protect DNF tail
- `0.15 < σ ≤ 0.30 m` → aim at the edge (10.50) so both +1 and +0.5 are in reach
- `σ > 0.30 m` → concede +1, target +0.5 only (aim ~10.75), or go All-out if opponents are also struggling
- `σ > 0.50 m` → don't trust the stop controller; reduce scope or recalibrate before competing

## Using the spreadsheet

Open `strategy-decision-matrix.csv` in Excel (or Google Sheets / LibreOffice).

1. Update the **INPUTS** block from recent runs.
2. The **STRATEGIES** table recomputes automatically.
3. Read `E[stop_bonus]` (column K) and `t_finish` (column E); apply the decision rule above.

If Excel uses `;` as list separator (BR locale), do Find-and-Replace on the formulas: `,` → `;` within `NORM.DIST(...)` calls. Or save as `.xlsx` once and Excel will normalize.

## Open items

- Need ≥10 logged runs to estimate `past_sigma` reliably.
- Crash / lane-departure rates (`p_depart_*`) are currently guesses — log actual departures per strategy.
- Model assumes Gaussian stop distribution; validate with a Q-Q plot once data arrives. Heavy tails (e.g., occasional brake-onset failure) would justify switching to a mixture model.
- Opponent modeling is qualitative. If bracket data becomes available, add a column `P(opponent bonus ≥ ours)` and compute expected wins.

## Related pages

- [[competition-rules]] — scoring rules
- [[speed-profile-calculator]] — bang-bang derivation used in `d_switch` and `v_peak`
- [[braking-controller]] — how `d_margin` can be folded into `past_mu`
- [[weight-transfer-analysis]] — why `a_brake << a_max`
- [[control-deep-dive]] — overall control architecture
