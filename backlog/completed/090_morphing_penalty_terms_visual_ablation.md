# 090 — Placement engine: argmax departure along gradient line (1D spline / 2D Coons-band) + visual ablation

> **Closed 2026-12-18 as merged into #228: error-driven placement (argmax departure from P1) is one candidate placement law there.**

- Stage: 4
- Module: GEOMORPH / INTERPOLATE / VALIDATE
- Complexity: hard
- Status: parked (2026-07-18 — see Verdict at tail)
- Depends on: 092 (slope-lines / contour correspondence — define band and cross-direction), 088 (gradient_field), 089 (patch label — strategy), 091 (Hormann — 1D sampler), 087; refine.cpp
- Blocks: —

## Goal

"Where and how to place point" — **root unsolved question** (040 centroid useless on flat;
072 midpoint WORSENS 794→1069; 077/083/084 grope for "bottom on axis"). Make placement
**principled:** place where higher-order surface **deviates most from flat P1** —
exactly there new node adds maximum shape (a-posteriori error-driven refinement / equidistribution
of deviation). **Geometry (slivers) — secondary criterion; primary — shape departure.**

## Principle (core of task)

```
on patch between contour N and N+1:
   q* = argmax_q | S(q) − P1(q) |          // S — higher-order, BUILT ALONG gradient (088)
   z(q*) = clamp( S(q*), bracket )
iterate while max-departure doesn't drop < tolerance   (equidistribution)
```

- `S` built **along slope-line band (092)** (= integral curve of gradient 088 between
  corresponding points of contours N and N+1), not across arbitrary triangle edges.
- penalties (`gradientDivergence`, `bending`) — **terms in departure/quality assessment, NOT gates
  atop centroid** (old frame was broken — see "History" below).

## Two geometries S — selection by patch label (089)

- **Spline (1D, for `Slope`):** cubic Hermite ALONG line of steepest descent (ends — depths of
  contours N/N+1, tangents — gradient 088). Place point at **t\* = argmax curvature / chord departure**
  (profile inflection), NOT t=0.5. This is 1D version of Hormann (091).
- **Coons-band (2D, for `Channel`/`Ridge`):** patch with two isobath sides and two gradient-line
  sides; point at **2D-argmax departure** → lands on **feature axis at its extremum**
  (bottom/ridge). Coincides with converging "bottom on axis" 083/084/077, but **derived principally**.
- **`Flat` (089):** departure≈0 → **don't insert** (centroid useless — finding from 040).
- **`Wall`/`Scarp`:** don't smooth across (`featurePreserve`).

## What to do (minimally, without god-class)

- `struct PlacementScore` — evaluate candidate q as SUM of terms `{bool on; double weight}` (one
  `MorphConfig`, no magic numbers):
  - **`departure`** (primary): `|S(q) − P1(q)|` — by it argmax selects placement.
  - **`gradientDivergence`**: penalty for divergence of inserted surface tangent from
    gradient 088 direction.
  - **`bending`**: Wardetzky θ²-hinge / MDSB |H| (locally per 1-ring) — penalty for crease.
  - **`bracketViolation`**: hard-reject (weight ∞).
  - **`featurePreserve`**: don't penalize sharpness on `Wall`/`Scarp`/`Ridge`.
- Placement in existing greedy refine: per pass — select patch (label 089) → build `S`
  along gradient → find q\* (1D `t*` for spline / 2D argmax for Coons) → insert if
  `departure > threshold` and not rejected by terms; rebuild TIN; repeat. **No PQ from 6 kinds, no
  god-class** `PointInsertionPlanner`.
- **Insertion integer:** q\* rounded to grid strictly inside face (snap ≤1 cell, v2-relax);
  exact predicates untouched (C3). `z = clamp(S(q*), bracket)`.
- Weights/toggles exposed to `viewer-export`.

## Gate + test (ABLATION — author requirement)

- **Gate (/view):** toggles per term; render **WITH term and WITHOUT** side-by-side; SEPARATELY show
  **where node landed** (on axis / in inflection) vs centroid — shows placement now makes sense. This is
  "visually compare method and parameter impact" ([[gate-is-3d-viewer]]).
- **Invariant tests:** (1) on synthetic channel node lands **on axis** (close to thalweg), not at
  centroid; (2) on slope — at profile inflection; (3) `Flat` → 0 insertions; (4) **max-departure after insertion
  drops** (equidistribution converges); (5) `bracketViolation=∞` → 0 bracket violations; (6) each
  term independently toggleable; (7) originals/predicates untouched, determinism.
- **Skeptic:** P1 near-optimal on smooth dense input → effect visible on generalized/sparse
  (086); run on real generalized input ([[worst-case-not-average]], [[suspect-own-implementation-first]]).

## Public sources

- **Error-driven / a-posteriori adaptive refinement, equidistribution of interpolation deviation** — Rippa
  1992 (data-dependent / error indicators); Dyn-Levin-Rippa 1990; general adaptive mesh refinement.
- **Interpolation along gradient between contours** — Hormann-Spinello-Schröder 2003 (= task 091).
- **Coons** per-triangle/band — Coons 1967; Farin CAGD (already in GLOSSARY).
- **Penalty terms:** Wardetzky-Bergou-Harmon-Zorin-Grinspun 2007 (hinge θ²); Meyer-Desbrun-Schröder-Barr
  2003 (|H|/cotan-Laplacian); Hildebrandt-Polthier 2007 (deviation-bounded fairing ≈ bracket).
- Gradient direction field — Mancinelli-Livesu-Puppo 2019 (via 088). Add to GLOSSARY
  "error-driven placement / departure-from-P1" at implementation.

## Frame history (why rewritten)

First version of 090 placed insertion at **centroid** and hung penalties as **gates** —
geometry-first, exactly anti-pattern "placement divorced from shape". Rewritten to **error-driven
placement** (placement = argmax of departure along gradient) after discussion with author: Coons/spline — not
pure *evaluators*, but **pointers to max-departure location**. This also explains why Coons itself didn't beat P1 (043) —
it was called an evaluator, not a location pointer.

## Clean-room notes

Methods public; raster no; `S` — sampler (float advisory), exact predicates untouched; insertion
integer snap≤1 (C3); confidence carried (C5). Weights — stop-flags (tune only to per-region
RMSE / visual acceptance).

## Don't do

- No `PointInsertionPlanner` god-class/PQ/`CandidateKind`/8-weight vector (YAGNI).
- No global fairing solve. No centroid-as-place (only degenerate fallback to `Flat`, where we don't
  insert anyway). No spline-t=0.5 (dead-end in `refineSliversInterior`).

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current, gated behind 092/091; TWO #117 constraints are now binding: (a) NO placement on
flats (case-2, author 2026-07-06); (b) placement has a saturation budget — past the field optimum
extra points HURT (F4/X4: p1 quality degrades past ~600 pts on the 401 scene), so 'where' includes
'when to stop'.
CHECK SOUNDING: upscale_lab insert variants (regional RMSE + wrinkle gauge + counters) at equal budgets;
worst-case rule per region, not global average.

## Verdict (2026-07-18, backlog review — PARKED)

The QUESTION here ("where to place a point" — principled placement) is precisely the live
frontier. The MECHANISM is not: argmax |higher-order − P1| places points where the higher-order
surface departs most, and #131 measured that these surfaces depart most exactly where they are
WRONG — they invent curvature in information gaps (ct: pit 0.782 vs naive 0.664, escarp 0.642 vs
0.513). Argmax-departure would concentrate insertions at the estimator's failure sites. Placement
is now attacked STRUCTURE-first (#139 channel axis / bridge faces, #136 elastic z, #083/#120
skeleton). Revive this error-driven mechanism only if structure-first stalls AND an estimator
earns trust on the scoreboard where it would steer placement.
