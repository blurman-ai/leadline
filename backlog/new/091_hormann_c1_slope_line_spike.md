# 091 — SPIKE: Hormann C1 slope-line reconstruction vs naive P1 (kill-criterion)

- Stage: 3/4
- Module: INTERPOLATE
- Complexity: hard
- Depends on: 092 (correspondence + slope-lines — gives distance to bounding contours), 088 (gradient), 083, 087, 030
- Blocks: —

## Goal

Only method from all three docs we **haven't tried**. Hormann-Spinello-Schröder
interpolates depth **along gradient line** between two bounding contours by distance to
each — this is reconstruction-from-sparse-contours, **not** steered-MLS / C1-macroelements which
lost to P1 (030/043/063). Hypothesis 086: on generalized/sparse input morphology pays off → there
Hormann may win. **Spike with cutoff criterion**, not feature.

## What to do

- **FIRST read full Hormann-Spinello-Schröder PDF (VMV 2003)** — claim about singularities
  (ridge/valley/summit/pit/saddle) confirmed only from abstract. Don't code before reading.
- `src/interpolate/hormann_sampler.{h,cpp}` (or spike branch): depth sampler along gradient line
  (088) — univariate Hermite by shortest-distance to two bounding contours. This is **SAMPLER** (like
  `geomorphDepthAt`), not geometry insertion: originals exact, predicates untouched (C3). If sample
  becomes inserted vertex — snap≤1 cell (v2-relax) + bracket-clamp.
- **Spike frame with kill-criterion:** success = lower per-region RMSE on **generalized/sparse**
  chart (mode 086), measure `error_metrics`. Lost like 030/043 → record honest negative in
  JOURNEY/DECISIONS and close. No "assumed win".
- **C5:** sampler emits confidence like `geomorphDepthAt`.

## Gate + test

- **Gate (/view):** naive↔Hormann toggle on sparse-contour tile (fits into ablation 090).
- **Invariant:** bracket holds, originals exact, RMSE-vs-truth recorded **per-region** (not global —
  [[worst-case-not-average]]). Visual gate: no visible degradation anywhere.

## Public sources

- Hormann, Spinello & Schröder, **"C1-continuous Terrain Reconstruction from Sparse Contours"**, VMV
  2003, pp. 289-297 (public author PDF, Caltech authors library). Re-implementable clean-room.
- SSSC (Ardiansyah & Yokoyama 2002, DOI 10.1016/S0924-2716(02)00117-X) — raster DEM, cite as
  lineage, **don't implement** (C2).

## Clean-room notes

Hormann — public method (yes). SSSC — raster, don't use (C2). Raster? No — sampler over TIN/contour-graph.
C3 — sampler, not predicate.

## Don't do

Don't implement SSSC. Don't submit as feature before passing kill-criterion. Don't insert Hormann-samples
as vertices without snap≤1 + bracket.
