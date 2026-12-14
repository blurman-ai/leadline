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
- [ ] The term is documented in `DECISIONS.md` with its public source, and the field stays in [0, 1].
- [ ] On the three #172 windows: high-confidence error share drops (trench ≤ 50 %, GR3 ≤ 35 %, GR4 ≤ 30 %)
      while the hatching does not swallow the areas that are genuinely fine (low-confidence share stays
      within +5 points of today on GR3/GR4).
- [ ] `tests/confidence_test.cpp` case that fails on today's field: a synthetic node pushed 3× the level
      interval away from its bracket must score below the 0.55 threshold.
- [ ] No depth changes: the isobath geometry is byte-identical before/after (confidence only).

## Rules
Confidence is a report, never a correction: this ticket must not move a single height. Report the census
before/after per scene in `backlog/glm/conf208/`.
