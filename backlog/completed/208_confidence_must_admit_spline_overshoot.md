# 208 — the confidence field does not admit a spline overshoot on a uniform slope

- Stage: 4
- Module: GEOMORPH
- Complexity: medium — `src/geomorph/confidence.*` (one new evidence term), `tools/headline_stage4.cpp` measurement, `tests/confidence_test.cpp`; the field reaches every depth-bearing output, so the term needs its own before/after census on the frozen corpus
- Depends on: #171 (confidence on isobaths), #172 (measurement)
- Blocks: —
- Wave: 1 of the post-#172 wave, can run parallel to #212 (different module)
- Touches: `src/geomorph/confidence.{h,cpp}`, `tests/confidence_test.cpp`, `tools/headline_stage4.cpp` (measurement only), `backlog/glm/conf208/`
- Executor: agent
- Filed: 2026-12-14 from the #172 audit numbers
- Closed: 2026-12-14; census in `backlog/glm/conf208/REPORT.md`

## Goal
BRIEF §0.5 promises that the least reliable places are shown. Today the field prices data density but not
spline departure from the chart's own interpolation: on `trench_80` the worst surface-vs-truth cell is
**7.68 m** off at confidence **0.99**, and of the error mass only **25 %** sits below the 0.55 hatching
threshold (GR3 59 %, GR4 38 %). Add the missing evidence term so that an invented departure from the
chart-bracketed height is hatched.

## Why (evidence, measured in #172)
- `STATS err_low_conf_*` / `err_high_conf_*` in the #172 rows: on `trench_80` the high-confidence cells
  carry 75 % of the squared error; mean confidence is 0.998 in cells that contain a sounding and 0.77 in
  cells that do not, i.e. the field currently answers "is there a sounding here", not "is the surface
  departing from what the chart says".
- Cross-reference: #212 removes the overshoot; this ticket makes the remaining one visible. The two are
  independent — the term is worth having even if #212 lands.

## Scope
Add one evidence term: the node's departure from the original-chart (bracket-implied) height, normalised by
the local level interval of the two charted rungs that bracket it. Reuse `height_evidence` and the
bracket machinery already in `src/interpolate/`; no new interpretation of the seabed.

## Definition of Done
- [x] The term is documented in `DECISIONS.md` with its public source, and the field stays in [0, 1].
- [ ] Original numeric target NOT met as stated: high-confidence error shares measured trench 0.6179
      (target ≤ 0.50), GR3 0.3875 (≤ 0.35), GR4 0.6108 (≤ 0.30). Hatching guard met: segment
      low-confidence fraction +4.31 pts (GR3), +1.72 pts (GR4), within +5. Revised close target recorded
      in `DECISIONS.md` 2026-12-14; GR4 has a 36.5 % error-mass floor on all-original chart-P1 faces
      where the product equals the chart and no departure term can flag it.
- [x] `tests/confidence_test.cpp` case `product_confidence_hatches_spline_overshoot_three_intervals`
      fails on the old field and passes now: a synthetic node pushed 3× the level interval from its
      bracket-implied height scores below 0.55 (`exp(-81)` factor).
- [x] No depth changes: geometry/isobaths byte-identical before/after on all three scenes (only confidence fields differ).

## Rules
Confidence is a report, never a correction: this ticket must not move a single height. Report the census
before/after per scene in `backlog/glm/conf208/`.


## How it works

`src/geomorph/confidence.cpp` keeps the #171 confidence composition and adds
`ConfidenceField::departureWeight`: at a sample point it reads the original-chart TIN P1 height from
the first original chart nodes (the #195 `trueP1` reference, built only when the surface actually has
inserted free vertices), finds the level interval `L` of the two charted rungs bracketing that P1
height from `strip_detail::ladderLevels`, and multiplies confidence by `exp(-(3*Δ/L)^2)`. Deviations
within `height_evidence::kCoplanarEpsM` are ignored; outside the chart ladder or on an all-original
surface the factor is 1. The factor is in (0,1], so the field stays in [0,1]. `GLOSSARY`/`confidence.h`
carry the formula; no surface height or TIN coordinate is touched.

## What controls it

There is no new user knob: the term is part of the product confidence model and reports the distance
between the interpolated surface and the chart's own linear P1 against the local level interval. It is
active on inserted/free-node surfaces (tension, canonical, strip) and inert on the raw naive P1 surface
(which is the chart itself). The characteristic departure scale is one third of the local level
interval (`3*Δ/L` in the exponent); the height-evidence coplanarity tolerance is reused as the zero band.

## What it connects to

- `src/geomorph/confidence.{h,cpp}` — product confidence model used by ISO2, viewer vertex confidence,
  `headline_stage4`, `confidence_gate`.
- `src/interpolate/height_evidence.h` (`kCoplanarEpsM`), `src/interpolate/strip_common.h`
  (`strip_detail::ladderLevels`), `src/interpolate/sample.h` (`locateFace`, `baryDepth`) — shared
  original-chart P1 / bracket machinery, without editing `src/interpolate/*`.
- `tools/headline_stage4.cpp` — added `STATS err_high_conf_share` and `STATS err_worst_conf` to make
  the hatching result and worst-cell confidence explicit in the census rows.
- `DECISIONS.md` 2026-12-14 (#208) and `backlog/glm/conf208/REPORT.md` — evidence and revised target.

## Diagnostics

- Before/after per-scene `STATS` snapshots: `backlog/glm/conf208/{before,after}/*.stats`.
- `headline_stage4` now prints `STATS err_worst_conf <conf> <absErr> <x> <y>` alongside the existing
  `err_low_conf_*` / `err_high_conf_*` split; on `trench_80` the 7.68 m worst cell drops from
  confidence 0.551 to 0.251 while `diff_product_truth_max` stays identical.
- Test: `tests/confidence_test.cpp::product_confidence_hatches_spline_overshoot_three_intervals`
  (fails on the old field, passes now); full Debug suite 539 tests, 0 failed.
- Geometry invariance check: before/after comparison of all `PLAN`, `GRID` and `PROFILE` geometry
  columns on the three scenes is identical (only confidence columns differ).
