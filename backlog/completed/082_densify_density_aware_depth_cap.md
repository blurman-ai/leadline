# 082 — Isobath densification: depth-cap + density-adaptive stride

- Stage: 3/4
- Module: CONTOUR / INGEST
- Complexity: medium
- Depends on: contour_tin (exists), densify (main.cpp)

## Problem (found by code review 2026-06-23)
Current densify (`densifiedLevels`, src/main.cpp:127) inserts intermediate depth levels between adjacent
source-chart levels with **FIXED stride** `interval` (default 1 m), uniform across map. Doesn't account for:
1. **Local data density.** Away from shore soundings/contours are sparse — densifying equally = inventing
   detail without support. Need: densification stride SPARSER where data is sparse.
2. **Depth.** No limit — synthetic isobaths generated at all depths. Need **depth-cap**: don't densify below
   threshold (not our scenario, sparse data).
Only current adaptivity is coarse-global (main.cpp:704): interval by overall chart depth range, not by
local density.

## What to do
- **depth-cap (config param, DEFAULT 50 m).** Don't generate intermediate levels/isobaths for areas deeper
  than cap. Implement as field in densify options (e.g., `DensifyParams{ double maxDepth = 50.0; ... }`),
  pass to CLI `densify`/Stage-3/4. Don't emit levels deeper than maxDepth (keep source-levels as-is — we
  don't invent them). Fix default in DECISIONS.
- **density-adaptive stride.** Local densification stride depends on source data density: where soundings/
  contour vertices are sparse — LARGER interval (less synthetic). Density proxy: mean edge length of TIN
  locally (large faces = sparse), OR distance to nearest source node, OR count of source nodes in window.
  Stride = clamp(baseInterval × f(density)). Principle is public (adaptive densif. by data support), concrete
  proxy is ours (mark in JOURNEY/DECISIONS as mini-know-how, as §46).
- Densification stays in bracket (synthetic isobath strictly between source-contours — don't violate invariant).

## Acceptance (DoD)
- **depth-cap:** on real chart with depths >50 m synthetic isobaths do NOT appear deeper than cap; cap is
  config, default 50. Test: count of levels with/without cap; no synthetic level > maxDepth.
- **density-adaptive:** in sparse-data area FEWER synthetic isobaths generated than dense area at same
  baseInterval. Test on fixture with clearly different density (segment count in dense zone > sparse zone).
  Bracket holds. Determinism.
- Gate: densify before/after (uniform vs density-adaptive + depth-cap) on real chart — visible that depth/
  sparse areas have less synthetic.
- Project rule: gate + test.

## Clean-room
- Principle "don't interpolate finer than data supports" is public (data-support / sampling theory). Concrete
  density proxy (edge length / distance to node) is our engineering specialization, mark it.
- bracket-invariant (synthetic between source-contours) — inviolable.


## ✅ Completed (2026-06-23)
Implemented (commit below). depth-cap maxDepth=50m (config) + density-adaptive stride by mean TIN edge length.
On US3AK12M cap removed deep levels, adaptive −63% segments. 6 tests, bracket holds, determinism. Gate
gates/082_densify_density_cap.png. DECISIONS updated.
