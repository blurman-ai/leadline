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

## Spike log 2026-07-11 (autonomous session) — MEASURED, split verdict

Paper READ IN FULL first (task requirement): local PDF `data/refs/Hormann-Spinello-Schroeder-
2003_*.pdf`, method digest `docs/refs/HORMANN_2003_PROFILE_DIGEST.md`. Replay implemented in
`tools/upscale_lab.cpp` (horm-lin = eq. 2, horm-C1 = eq. 4 + eq. 5 slopes, closest-point interior
assignment; strips not bounded by two ladder rungs skipped and counted; formula@sub row = the
production estimator on the SAME node subset for fair comparison).

- **PASSED its own kill criterion** ("lower per-region RMSE on generalized/sparse chart, mode
  086"): thinned 5 m — better in ALL regions (channel mean|err| 1.138 vs 1.658, bank 1.590 vs
  1.792, slope 1.406 vs 1.569); thinned 2.5 m — channel+slope better, bank −8%; raw 2.5 m —
  channel 0.407 vs 0.726. Loses only on the RAW 5 m scene (vertex density unreal — hLocal lesson).
- **FAILED the real-chart held-out CV as a composite**: US5CA13M −37%, US4AK3DA −16%, US5NY1CM
  −81% (geomorph: +4.8/+2.0/+4.5). Mechanism: held-out soundings sit at extrema; a bracket-bounded
  between-contour profile cannot predict them; the HSS model has NO soundings (paper assumption).
- **Verdict (ALGO_WIKI "HSS-2003 shortest-distance profile"): ADOPT-AS-PRIOR between contours,
  REJECTED as sounding-blind composite.** Production shape: replace the P1 sag between contours
  where no sounding influence reaches; keep 042 sounding anchoring; judge by isobath eye +
  full-field промеры (held-out CV alone measures anchor prediction, not base quality).
- Named next промер: verif_gate nearshore strip + HSS column (the sounding-free strip is the
  method's exact home; naive bows it tens of meters — isobath eye 2026-07-11); wrinkle gauge and
  isobath-eye confetti not worse after integration. Caveat to carry: raw-5m bank horm-C1 pathology
  (−90.6% median — one-sided eq. 5 slopes at the bank ring) — diagnose at productization.

## Productization step 2026-07-11 (same night) — sampler module + named промеры executed

`src/interpolate/hormann_profile.{h,cpp}` (the task's named home): LevelLines, hormannAt,
hormannAtDepth; lab deduped onto it; known-answer tests (uniform strip == linear exactly;
non-uniform ladder bends AND keeps the bracket — monotone eq. 4; strip picking; determinism).
- verif_gate nearshore strip (HSS home turf): hormC1 rmse 0.251 — best of three (naive 0.256,
  geomorph 0.373), coverage 4994/6655. Gain modest for a named reason: the shore-to-first-rung
  band is outside the ladder (fallback), and eq. 5 degenerates to one-sided at the shallow end —
  the fixture needs the COASTLINE as a level-0 rung to give the profile its shore anchor (named
  next fixture step).
- isobath eye, H family: v2 — bow gone, 2/4 components, 0 noise islands, turn 6.7/11.3 deg;
  corridor blobs = channel-machinery territory. v1 — cleanest lines but LENGTH 1098 vs truth 2563
  (sounding-encoded mounds invisible to a contours-only prior). Both images in gates/, gallery
  updated. The three промера (full-field, CV-at-soundings, isobath eye) now agree on one verdict:
  ADOPT-AS-PRIOR between contours + sounding anchoring on top.

## Verdict (2026-07-18, backlog review — fold: spike ANSWERED)

CLOSED as answered. The three промера above agreed on "ADOPT-AS-PRIOR between contours + sounding
anchoring on top" — that verdict shipped as `ZRule::Hss`/`Case1` over `hormann_profile`. The #131
scoreboard then scoped exactly where the prior wins: nearshore ONLY (hss 0.127 / case1 0.130 vs
naive 0.150, population = 26745 stride-1 nodes); it loses every other category. A C1 upgrade of a
prior that loses outside its home has no measured demand — the C1 question dies with the scope.
