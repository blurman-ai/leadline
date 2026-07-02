# 089 — Robust feature detection on real data (close 064) + thin BathyFeature facade

> ⛔ **SUPERSEDED by #113 (2026-07-02).** The first facade slice shipped (`feature_label.{h,cpp}`,
> c068f28/ca8a533), but the classifier surface has since moved to the **merge-tree + persistence** approach
> (#113; target architecture Morse-Smale #108; "why" overlay #114; vertex provenance #115). JOURNEY 2026-07-02
> documents the retired-classifier gate. Kept for the BathyFeature-facade idea and the geomorphon citations —
> **do not implement 089 as written; track #113.**

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 087 (negative result: BPI/TPI rejected), 088 (gradient_field),
  042/062/064/067 (existing detection + spike)
- Blocks: 090

## Goal

042 "completed", but spike **064** showed massive over-detect on real seabed: `detectBankLifts`
~298 banks/tile, max 1125, absurd amplitudes up to **546 m** — because "flat triangle" itself
is NOT bank criterion, and 062 showed single-scale plan curvature doesn't localize banks.
**First fix criterion on real data, then** consolidate scattered classification
(corridor / bank_pit / thalweg / wall_zdouble / curvature) into one **thin facade** `BathyFeature`.
**Don't wrap broken detector in pretty facade** — facade would be broken with it.

## Architectural frame: Geomorphons live here, not in 087

087 established negative result: BPI/TPI by k-ring doesn't separate real features from edges,
walls, contour bends, and isobaths. So 089 **doesn't consume `bpiAt`** and doesn't build classifier around BPI.

089 answers "what shape is this?" and therefore **TIN-native
Geomorphon-like classifier** must live exactly here:
- class scores `Pit/Bank/Channel/Ridge/Slope/Flat/Unknown`;
- scale persistence;
- score margin / confidence;
- rule for `Unknown` with weak support, close scores, or one-sided signal;
- viewer diagnostics with decision explanation.

Don't mix levels: 089 doesn't spawn its own BPI and doesn't mask BPI threshold as new classifier.

## First visible facade slice (2026-06-24)

First working classification layer **without BPI** made:
- `src/geomorph/feature_label.{h,cpp}`: `BathyFeature` + thin `classifyFace(...)`.
- Old `detectBankLifts` evidence not used as final `Pit/Bank`: too noisy for
  089 facade.
- Priorities: domain-frame/hull → `Unknown`; `Channel` via `classifyCorridor`; `Bank` via
  `bankMembershipAt` + ridge support; `Flat/Slope` only as internal fallback.
- `Wall` not returned from horizontal TIN face. In viewer drawn as separate vertical
  curtain geometry from chart wall polyline.
- Viewer export draws only final layers `classification/Bank|Channel|Wall`; diagnostic
  `Pit/Ridge/Slope/Flat` not output as result to avoid false positives.
- Tests: `feature_label_classifies_corridor_shapes`,
  `feature_label_does_not_turn_wall_faces_into_horizontal_wall`.

Current analytic viewer-export gives:
`Wall=30, Bank=15, Channel=69`.
Coordinate check after bbox/hull filter: `Bank` no longer has scene frame (`x=0/1000`,
`y=1000`); `Wall` — vertical band `x=770`, `y=220..510`, `z≈0..24.76`.
This is still **not final score-based Geomorphon-like classifier**: no score margin/confidence and no
real-tile regression. But already visible classification facade, not BPI and not old
`bank_lift` over-detect.

## Verify first (audit interrupted)

Run detection on real tile, **reproduce count from 064** (banks/tile, amplitudes), see
over-detect with eyes. Don't conclude "fixed" without this ([[verify-on-real-data]], [[worst-case-not-average]]).

## What to do

- **Robust criterion** (fork from 064, all TIN-native): bank/pit requires MULTIPLE signals
  together, not just "flat face":
  - closure/partial loop encirclement (`contour_loop::stitchLoops`/`pointInLoop` — exists);
  - multi-scale shape/support evidence **without BPI**: local trend model, gradient field, curvature,
    corridor/thalweg evidence, angular support by TIN-neighborhood;
  - one-sided signal at boundary downgrade → `Unknown`/low confidence, not compact feature;
  - sounding strictly INSIDE closed loop (deep/shoal-bias — exists);
  - min area/relief significance above background.
- **TIN-native Geomorphon-like classifier** (NOT raster port):
  - input: angular sector signs/support/balance, gradient field from 088, plan curvature/corridor evidence,
    local residual over trend;
  - scores: `pit`, `bank`, `channel`, `ridge`, `slope`, `flat`;
  - final label = argmax only if `maxScore >= minScore` and `maxScore-secondBest >= minScoreMargin`;
  - else `Unknown`;
  - thresholds derived from leadline data (percentiles/MAD/clicked validation), not from others' tables.
- Thresholds — **percentile/relative** (not absolute depth), stop-flags (tune only to
  per-region metric, not "by eye").
- **Thin facade** `src/geomorph/feature_label.{h,cpp}`: `enum class BathyFeature{Unknown,Flat,Slope,
  Bank,Pit,Channel,Ridge,Wall,Scarp}` + one free function `classifyFace(...)` that ONLY
  dispatches to existing/fixed operators (`faceSlope`/`gradient_field` 088, `classifyCorridor`,
  fixed bank/pit, wall-flag DCEL). **NOT god-class** `BathymetricFeatureDetector`.
- **Wall ≠ threshold synthesis:** read DCEL wall-flag (walls = chart features). `Scarp` by threshold
  slope+curvature WITHOUT chart-wall = discriminator **032** (`needs-citation` stop-flag) → for now
  return `Unknown`, don't ship threshold-scarp.
- **Confidence (C5):** label carries confidence from `bankMembershipAt` ∈[0,1] / `confidenceAt`.

## Gate + test (visual comparison of criteria — author requirement)

- **Gate (/view):** color faces by `BathyFeature` + layer "**old criterion vs new**" side-by-side
  on real tile — shows over-detect from 064 gone (banks in units, not hundreds), real banks/channels remain.
  Diagnostics for selected vertex/face: angular signs, angular coverage, sampling confidence,
  residual/trend, curvature/corridor evidence, per-class scores, final label, confidence.
- **Invariant tests:** (1) synthetic: gaussian bump→Bank, −bump→Pit, channel→Channel, ridge→Ridge,
  plane→Slope, const→Flat, chart-wall→Wall; (2) **regression on real tile:** bank count < sanity threshold
  (not hundreds), max amplitude in reasonable range — **close 064 as test**, not spike; (3) one-sided contour-boundary
  artifact → `Unknown`/low confidence, not `Pit/Bank`; (4) clicked weak pit survives while boundary artifact goes `Unknown`;
  (5) determinism; (6) `classifyFace` calls existing operators, doesn't re-derive curvature (else boundary wrong — stop).

## Public sources

- Wood 1996 (morphometry / closure); Calder & Mayer 2003 + IHO S-44
  (shoal/deep-bias); Fisher-Wood-Cheng 2004 multi-scale (via 062). All already in DECISIONS 2026-06-21.
- Geomorphons as public idea source: Jasiewicz & Stepinski, 2013, *Geomorphons — a pattern
  recognition approach to classification and mapping of landforms*; GRASS GIS `r.geomorphon`; ESRI
  Geomorphon Landforms documentation. Take only general raster idea: 8 directions, ternary
  signs, visibility angle, pattern recognition, landform templates.
- TIN-native adaptation (`angular sectors`, `k-ring shell`, `samplingConfidence`, `plusBalance`,
  `minusBalance`, score formulas) — **our engineering adaptation**, not cited algorithm from paper.
- Facade — project consolidation policy (not method).

## Clean-room notes

Methods public; raster no (all DCEL/contour-graph); facade has zero new detection math;
confidence carried (C5). Sign — depth, don't flip.
Don't search literature for `plusBalance`/`minusBalance`/`samplingConfidence`: project-local terms.

## Don't do

- Don't wrap broken criterion. No `BathymetricFeatureDetector` god-class (12 deliverables).
- No threshold-scarp (032). No second enum in core — if demo needed, view-type in `export/`.
- Don't resample TIN to raster. Don't transcribe others' Geomorphons thresholds/templates as ready
  rules for bathymetry.
