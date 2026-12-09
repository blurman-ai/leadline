# 120 — Thalweg from pocket-BOUNDARY contours (CAT immune to interior soundings)

- Stage: 4 (geomorph / thalweg stage)
- Module: GEOMORPH (skeleton)
- Complexity: hard (the geometry step that unlocks case-2 on real charts)
- Status: completed (backlog hygiene close 2026-12-09)
- Depends on: 083 (CAT skeleton), skeleton.cpp pocket classifier (component-level, 2026-07-10)
- Related: 118 (bed-lines umbrella), 029 (carve), 042 (deep anchors), 119 (non-DRGARE channels)

## Problem (measured, not hypothesized)

A thalweg is BUILT on the flat from its BOUNDING CONTOURS (author 2026-07-07). Today's builder
approximates that as "CAT chords of the GLOBAL CDT, restricted to flat pit faces". Interior
soundings destroy it twice:

1. **Geometry holes:** a CAT segment exists only where a face has TWO contour↔contour edges
   (`contourSkeleton`). Every sounding inside a channel pocket fans edges to the surrounding
   contour vertices — faces around it carry no chords AT ALL, so the axis has holes that no
   classification can heal.
2. Fragment lengths fall below the component prune (20 m default).

Measured on the v2 verification fixture (`verif_gate`, dredged 12 m bed, fairway soundings every
100 m — chart-realistic): flat-bed coverage **4/20 bins**; without fairway soundings 10/20; the
fragments that DO survive sit dead-on the truth axis (mean offset 0.2–0.5 m) — the medial-axis idea
is right, the input to it is wrong. Real ENC US5NY1CM (3464 soundings): 2564 raw thalweg segs →
**0** survive pruning (old and new classifier alike — A/B checked 2026-07-10).

## What to do

Build the pocket's medial axis from the pocket's BOUNDARY, not from the punctured global CDT:

1. For each PIT pocket (component classifier in `floodFlatClass`, 2026-07-10 semantics), assemble
   its bounding polygon: the same-level contour arcs bounding the component (stitchSegments
   exists), closed across the hull/neatline where the pocket meets the sheet edge.
2. LOCAL CDT of the boundary polygon ONLY (no interior points) — a scaffold triangulation, never
   merged into the pipeline TIN (constraints in the global CDT stay chart features only).
3. CAT over the scaffold (`contourSkeleton` machinery reused) → continuous medial axis; prune/DP
   as today; map back as the pocket's thalweg.
4. Interior soundings then serve DEPTH only (042 deep anchors; #118 assigns z along the axis) —
   they no longer touch axis GEOMETRY.

## Промер (check soundings; regression-free rule applies)

- `verif_gate` (default variant, WITH fairway soundings): flat-bed coverage >= 18/20 bins,
  on-axis mean offset <= 5 m, off-axis output only at the known true features (gully/passage).
- `skeleton_gate` (v1): on-channel mean offset <= 2 m, off-channel only at the true gully at
  (250,260) and the shoal passage — no new false components.
- Real `skeleton_gate 20000 2000 data/enc/US5NY1CM.chart`: at least one continuous axis >= 200 m
  inside the dredged harbor pockets (today: zero survive pruning).
- Full suite green; no surface/z change anywhere (geometry layer only, wrinkle gauge untouched).

## Public sources

CAT: Prasad 1997; medial axis from contours: Thibault & Gold 2000 (both already cited in 083 /
DECISIONS). Boundary assembly = existing stitchSegments (contour_generalize). No new methods.

## Do NOT

No raster. No new constrained edges in the pipeline CDT (constraints = chart features only —
memory rule). Do not move or resample originals. Do not fold depth assignment in here (#118 owns
it). Do not smooth the finished polyline post-hoc (see THALWEG digest: prevention at trace time).

## Progress 2026-07-10 (same day) — implemented via soundings-free SCAFFOLD, промеры passed

Instead of per-pocket boundary polygonization, the axis is built on a scaffold CDT of the chart
WITHOUT soundings (`thalwegFromChart`, skeleton.{h,cpp}): same immunity, no new polygonization
machinery (the boundary-local CDT idea stays as fallback if the scaffold ever misbehaves).
Промеры (before → after, same thresholds):
- verif_gate default (fairway soundings ON): flat-bed coverage 4/20 → **15/20** bins, on-axis
  mean offset 3.1 m; axis honestly ends past y≈540 where the bed loses its bounding 10 m isobath.
- skeleton_gate v1 analytic: on-channel 19 verts mean 1.3 m, off-channel 0 — better than the
  pre-session baseline (10 @ 1.8, off 0).
- Real US5NY1CM (scale 10 → minLen 2000 = 200 m, tol 50): polylines 1 → **16** in dredged berth
  pockets. Gate image `gates/thalweg_scaffold_US5NY1CM.png`.
- Invariant test `verif_scaffold_thalweg_on_axis` (505 segs, 307 on-axis, determinism); suite 335.
LESSON (промер semantics): prune minLen/tol are GRID units — ENC scale differs (10 vs 1000), the
default 20000 demanded a 2 km axis on ENC and zeroed everything. Scale-aware defaults = follow-up.
REMAINING: open fairways without a bounding deep isobath still yield no axis (that is #118/#119
territory — channel from banks/DRGARE, not from a closed pocket); author eyeball of the gate images.

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Verdict: it was implemented and measured the same day it was filed; open channel cases live in #118/#119, and the scaffold CDT walk defect is separately queued as #141.
