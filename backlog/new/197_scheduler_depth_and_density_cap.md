# 197 — Scheduler depth-cap and local source-density ratio cap

- Stage: 4
- Module: `interpolate` (`insert_scheduler`, `insert_generators`, `params`)
- Priority: high
- Status: new (filed from #195 shallow-water audit, 2026-12-13)
- Depends on: #082 (contour emission depth-cap), #153 (canonical adaptive insertion scheduler)

## Problem

#082 added `DensifyParams::maxDepth` (default 50 m) and density-adaptive stride to **contour
emission**, but the **insertion scheduler** (`InsertScheduler`, #153) has neither a depth cap
nor a local source-density ratio cap.

Measured on `GR4APP12.chart` (`--holdout 20`, default `budget = 4096`, `LL_SCHED_DIAG`):
- `0–10 m`: 3 vertices (0.1%)
- `10–30 m` (the 20 m working strip, 5,267 segments): **9 vertices (0.2%)**
- `30–50 m`: 16 vertices (0.4%)
- **All working depths `< 50 m` combined: 28 / 4,096 (0.7%)**
- `> 50 m` deep water: **4,068 / 4,096 (99.3%)**

Even at `budget = 32,768`, 94.3% of the 20 m contour on `GR4APP12` moved by `< 1 m`.
Because `InsertScheduler` prioritizes candidates by absolute plan-view defect area
`isobathDefectM2` (proportional to `widthM * meanEdgeM`), wide deep-water strips (>50 m)
consume 99%+ of the budget, starving shallow working depths (<50 m) and forcing huge
budgets to get any refinement where the chart actually has dense data.

## Goal

1. **Depth cap in the scheduler (`--sched-max-depth`, `SchedulerParams::maxDepth`, default `0.0` = off
   until #161 promotion):** do not insert vertices deeper than `maxDepth` (e.g. `50.0 m`).
2. **Local source-density ratio cap (`--sched-max-density-ratio`, `SchedulerParams::maxDensityRatio`,
   default `0.0` = off until #161 promotion):** cap inserted vertex density relative to the local
   original-chart vertex density by a factor `R` (e.g. `5.0`, corresponding to minimum local
   spacing `h_orig / sqrt(R)` where `h_orig` is the local original-TIN edge length at the
   candidate's original face). This creates variable-density regions automatically: dense shallow
   areas get finer spacing, sparse areas stay sparse, and no region is over-subdivided.

## Acceptance (DoD)

1. Both parameters exposed in `SchedulerParams` and `param_schema.cpp` (`--sched-max-depth`,
   `--sched-max-density-ratio`), defaulting to `0.0` so existing product behavior and tests are
   byte-identical when unset.
2. Unit tests in `tests/` verifying:
   - With `maxDepth > 0`, zero inserted vertices have `z > maxDepth` (while shallow faces still insert).
   - With `maxDensityRatio = R > 0`, inserted spacing respects `h_orig / sqrt(R)` on a fixture with
     two distinct density zones (dense zone gets finer spacing than sparse zone, neither exceeds `R`×
     source density).
   - Determinism preserved.
3. Real-data check sounding on `GR4APP12.chart` (`--holdout 20` and `--holdout 10`, `budget = 4096`):
   - `LL_SCHED_DIAG` confirms 100% of inserted vertices have `z <= 50 m` when `--sched-max-depth 50`.
   - Measure `dir=1` and `dir=0` error and visual contour quality on `GR4APP12` at small budgets
     (`1024–4096`) with `--sched-max-depth 50 --sched-max-density-ratio 5`.

## Clean-room

Standard sampling-density / local-feature-size refinement bound (`h_min(x) = h_orig(x) / sqrt(R)`
for 2D area-density ratio `R`, Ruppert / Shewchuk local feature size principle) and depth-domain
gating matching #082.
