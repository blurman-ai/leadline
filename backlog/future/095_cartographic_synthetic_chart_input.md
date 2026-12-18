# 095 — Lock synthetic chart as honest cartographic sparse input

> **Parked 2026-12-18: the #220 testbed builds chart-only synthetic scenes; revisit if a surface experiment needs a cartographic synthetic chart beyond it.**

- Stage: 1 (ingest / synthetic chart), affects stage 4 (geomorph/upscale validation)
- Module: INGEST / CHART / TESTS / VIEWER
- Complexity: medium
- Status: new
- Opened: 2026-06-24
- Related: 085 (viewer/probe, visually caught), 086 (isobath generalization), 094 (quay/wall and
  isobath at wall), 063/038 (RMSE/headline formulation)

## Context

In viewer it became clear that old synthetic formulation substituted the task: naive TIN received regular
DEM soundings and thus partially saw truth. After this, comparison `naive vs geomorph` was unfair:
truth was used both as input and as oracle.

Correct model: DEM/truth needed only as oracle for validation. Synthetic chart should look like
a generalized map at given scale: generalized isobaths, cartographic soundings, quay/walls,
and if needed neatline support for open triangulation. No regular grid of soundings in
`buildSparseChart` should exist.

## What to do

### 1. Lock source model of synthetic chart

- `buildSparseChart` for DEM/synthetic input should not use regular DEM-grid as `SOUNDING`.
- Contours built and generalized to target scale (`targetScaleDenom`, 086).
- Soundings selected as cartographic marks:
  - several points along channels/pits;
  - points outside channel;
  - vertices of banks/shoals;
  - no uniform scatter.
- Quay/walls remain separate line/break-line objects, not isobaths.
- Neatline support allowed only as technical support for open triangulation, not as
  “cartographic” soundings.

### 2. Visually finish synthetic scene

- Channel should not be blocked by edge hull triangles.
- Quay visible as separate line.
- 5 m isobath at quay should be offset from quay line, not coincide with it.
- Sufficient soundings in channel, outside channel, on banks and in pits.
- No excess clutter of points.

### 3. Sort out tests after honest sparse input

- Do not tune algorithm to old baseline with regular DEM points.
- If RMSE/headline budget tests break, temporarily disable/weaken exactly those old budget assertions.
- Open separate follow-up tasks to retune RMSE/headline for cartographic sparse input.

### 4. Explicit tests of new formulation

Minimum:

- `buildSparseChart` does not produce regular sounding grid.
- Source soundings exist in channel and outside channel.
- At least one bank/pit on synthetic scene.
- 5 m isobath at quay does not coincide with wall/quay line.
- Neatline support exists but not counted as cartographic soundings in semantic checks.

### 5. Separate point types

Currently everything lies in `chart.soundings`, including neatline support. This confuses upscale and metrics.

Need to introduce semantics, e.g.:

- `SoundingRole::Cartographic`
- `SoundingRole::NeatlineSupport`

CDT can use both types, but geomorph/upscale/RMSE should be able to ignore support points where
they are not cartographic observations.

## Gate

- `/view`: synthetic scene looks like cartographic sparse input, not DEM-grid.
- Layers show: quay, walls, isobaths, cartographic soundings, neatline/support (if enabled).
- Naive surface gets no regular hint from DEM.
- Geomorph/upscale after this formulation compared with truth as oracle, not as source of input
  points.

## Do NOT do

- Do not return regular sounding grid in `buildSparseChart`.
- Do not treat global RMSE as sole criterion until regional budgets retune.
- Do not mix cartographic soundings and technical support points in test expectations.

