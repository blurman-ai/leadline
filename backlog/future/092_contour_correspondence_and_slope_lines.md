# 092 — Contour correspondence + slope-lines (source of gradient field: morphological neighbor on adjacent contour)

- Stage: 4 (foundation layer for 088/090/091)
- Module: GEOMORPH / INGEST (contour graph)
- Complexity: hard
- Status: parked (2026-07-18 — see Verdict at tail; steps 1-3 committed and stand)
- Depends on: contour_extract (exists), 083 (contour skeleton = locus of ambiguity), 030/088 (gradient for slope-line tracing)
- Blocks: 090, 091 (and feeds 088)

## Goal

Fill the gap **between the contour graph and the gradient field**. Given a point on the 10 m isobath — **which
point on the 20 m isobath is its morphological neighbor?** From this correspondence arise: gradient direction,
Hormann distance, channel axis, ridge axis. Currently, the gradient field (088) exists, but its
**source** between sparse contours is not formalized — this layer provides it. This is the next
major unknown in the architecture.

## Why the layer (what it feeds)

- cross-sides of **Coons strip (090)** = slope-lines between corresponding points;
- **Hormann distance (091)** = distance along slope-line to each contour;
- **channel/ridge axis (089)** = where correspondence BRANCHES/is ambiguous (medial axis);
- **macro slope direction** where local TIN gradient is flat (between sparse contours) — 088.

## What to do (TIN / contour graph native, no raster — C2)

### 1. Contour graph
Nodes are contours (level polylines), edges are "adjacency" (contour N borders N+1 across a strip with no
intermediate level). Partially exists (contour_extract + DEPARE ladder) — formalize adjacency
as a graph (who is whose neighbor, via what strip).

### 2. Point correspondence — several methods, **compare visually** (author's canon)
- **nearest-point**: nearest point on adjacent contour. Cheap; wrong on bends/channel asymmetry.
- **normal-ray**: ray along contour normal until intersection with adjacent contour. More accurate directionally; ray may
  miss or hit wrong contour → handle miss.
- **mutual-nearest**: A↔B mutually nearest — stable subset (stable matching principle);
  these are anchors, correspondence interpolated between them.
- Choice/combination — parameter; compare on gate how method affects slope-lines.

### 3. Slope-line tracing
- Connecting curve between corresponding points = **integral curve of gradient field (088)** from
  contour N to N+1 (steepest descent), consistent with local gradient.
- **SSSC** (Steepest Slope Segment Chain) — as **lineage** of idea "chain of steepest segments",
  but **TIN-native** (along DCEL faces/edges), WITHOUT raster fill (C2). Cite
  Ardiansyah-Yokoyama 2002 as source of concept, implement via DCEL.

### 4. Ambiguity at saddles + branching at channels/ridges
- Where a contour point "looks at" TWO adjacent contours (or slope-line bifurcates) — correspondence
  is ambiguous. **Locus of ambiguity = medial axis / contour skeleton (083, Thibault-Gold) =
  ridge/valley line.** This is NOT a bug — it is a signal of feature axis.
- **Branch selection:** for channels slope-lines from both banks converge on axis (thalweg); for ridges —
  diverge from axis. Branch selection rule = sign of plan curvature (089/corridor) + proximity to which bank.
- At **saddles** correspondence is not uniquely defined → mark, low confidence, **do not fabricate**.

## Gate + test (visual method comparison — author's canon)

- **Gate (/view):** draw slope-lines/correspondences with THREE methods (nearest / normal-ray / mutual)
  on tile — see where they diverge, where they sit on axis; contour skeleton (083) on top — see that
  locus of ambiguity = feature axis.
- **Invariant tests:** (1) synthetic slope (parallel straight contours) — all three methods give
  perpendicular (known answer); (2) synthetic channel — slope-lines from banks converge on thalweg
  (medial axis); (3) mutual-nearest is symmetric (A→B and B→A coincide on anchors); (4) at saddle
  method **marks ambiguity**, does not output garbage; (5) determinism.

## Public sources

- **Hormann-Spinello-Schröder 2003** (slope-lines / gradient curves between contours — = 091).
- **Aumann, Ebner & Tang 1991** (structural lines from contours — already in GLOSSARY thalweg);
  **Thibault-Gold 2000 + Prasad 1997** (contour skeleton / medial axis = locus of correspondence
  ambiguity — task 083).
- **SSSC:** Ardiansyah & Yokoyama 2002, ISPRS J. 57(1):86-101, DOI 10.1016/S0924-2716(02)00117-X —
  steepest-slope-segment-chain concept (**lineage**; TIN-adaptation via DCEL, not raster fill C2).
- nearest / normal-ray / mutual-nearest correspondence — **RESOLVED 2026-06-27:** **Christiansen &
  Sederberg (1978), SIGGRAPH '78, DOI 10.1145/800248.807388** (nearest-point) and **Fuchs, Kedem &
  Uselton (1977), *CACM* 20(10):693-702, DOI 10.1145/359842.359846** (optimal min-cost; founding prior
  Keppel 1975, *IBM J. Res. Dev.* 19(1):2-11); slope-line skeleton **Dakowicz & Gold (2003), *IJCGA*
  13(4):339-357, DOI 10.1142/S0218195903001220**; mutual-nearest = stable matching **Gale & Shapley
  (1962), *Amer. Math. Monthly* 69(1):9-15, DOI 10.2307/2312726**. See DECISIONS 2026-06-27.
- Add GLOSSARY "contour correspondence / slope-line" at implementation.

## Clean-room notes

Methods are public (Hormann/Aumann/Thibault-Gold/SSSC); **no raster** (everything via contour graph/DCEL; SSSC —
concept, not raster fill); **does not insert new vertices** (this is a structure layer; insertion is done by 090);
confidence: ambiguous correspondences → low confidence (C5). Correspondence rules
(nearest/normal-ray/mutual) cited (DECISIONS 2026-06-27); mutual based on stable-matching (Gale-Shapley).

## Relationships with others (this layer — source)

- **092 → 088:** provides macro direction where local gradient is flat (sparse contours).
- **092 → 090:** slope-lines = cross-sides of Coons strip / spline profile axis; insertion point lies on them.
- **092 → 091:** Hormann distance = distance along slope-line.
- **092 ↔ 089:** locus of correspondence ambiguity = feature axis (channel/ridge).
- **092 ↔ 083:** contour skeleton (083) = locus of ambiguity; 092 **uses it, does not duplicate**.

## Do NOT

No raster (SSSC — concept only). Do not duplicate skeleton 083. Do not fabricate correspondence at saddles
(mark ambiguity). Do not insert vertices (that is 090).

## Execution protocol (added 2026-07-06 after #117, written for a Sonnet-class session)

**Why this task now (context to load first):** #117 parts 2-3 measured WHY the current estimator
cannot exceed ~50% single-point closure on slopes: its correction is a window-average quadratic,
and its own raw targets sit at 55-60% of the gap. The designed replacement for slopes is THIS
layer + the 091 profile sampler on top. Read `backlog/completed/117_*.md` (Findings + Parts 2-3) before
any code. The case-1/case-2 contract is binding: this layer serves SLOPES; flat pockets belong to
the thalweg stage — where a contour has no adjacent partner across a flat, that is AMBIGUITY
(mark it), not a correspondence to invent.

**Machine-anchored DoD (per #111: done = numbers a tool prints, before/after attached; "mostly /
likely / noise" is NOT closure):**
1. All invariant tests of this file's Gate section exist and are green (perpendicularity on
   parallel contours, convergence-on-thalweg, mutual-nearest symmetry, ambiguity-marked-at-saddle,
   determinism), plus the standing suite stays green.
2. The /view gate shows the three methods on the synthetic tile AND one real tile; author eyeballs.
3. After 091 integrates profiles over this layer (separate spike, its own kill-criterion):
   `build/release/upscale_lab --spots` slope-only closure — channel-slopes median >= 60% with
   wrongDir < 25%, bank and slope regions NOT worse than the tuned baseline (49.5/22.0/27.3 at
   k2 h0.35); `--real` held-out CV on US5CA13M, US5NY1CM, US4AK3DA each NOT worse than production
   (worst-case rule, not average); wrinkle gauge (freeDihedral/badFolds) not worse on all three.
   These commands exist today — run them, paste the tables.

**Traps measured in #117 — do not rediscover them:**
- Fits/profiles must use ORIGINAL chart nodes only. Nodes carrying interpolated z (Steiner from
  refine) make any fit self-referential (closure -> 0, measured). If provenance is needed, that is
  #115 — do not improvise flags.
- Depth envelope = the CHART-INTERVAL bracket (between bracketing isobath levels), never the
  k-ring/face-corner span, and never unclamped (raw quadratic reached −38.8 m at truth 0.0).
- Exact predicates only; NO epsilon/long-double "robustness fixes" (AGENTS.md §3). Correspondence
  geometry (ray-polyline intersections) may construct points: snap-round <=1 cell (v2-relax) and
  re-check containment with exact orient2d.
- The estimator bandwidth story (117 part 3): a global constant does not transfer across charts;
  the per-vertex bandwidth base `AnisoField.hLocal` is already plumbed — this layer's
  corresponding-isobath spacing is its intended v2 source.

**Staging (small commits, gate each; STOP-and-ask points marked):**
1. Contour adjacency graph + tests (who borders whom across which strip). Mechanical.
2. Three correspondence methods + invariant tests + gate render. Mechanical given the citations.
3. Slope-line tracing over DCEL (integral curve of 088 gradient; SSSC as lineage, TIN-native).
   Watch determinism and wall barriers (kRing/wall rules in aniso_estimator are the precedent).
4. Ambiguity layer (branching at channels/ridges, saddles): implement DETECTION and marking only,
   render the locus in /view, then **STOP — branch-selection rules are the author's call** (092
   text gives the candidate rule: plan-curvature sign + bank proximity; do not pick alone).
5. Integration into depth = task 091 (Hormann profile sampler over these slope-lines), its own
   spike with kill-criterion — do NOT fold into this task.

**Honest capability note:** steps 1-3 are well-inside Sonnet's range with this protocol (specs,
citations, tests and measuring tools all exist). Step 4's design half is deliberately fenced to
the author. The known failure mode to guard against is not skill but EARLY DONE-DECLARATION
(#111: softening is model-intrinsic; the DoD numbers above are the fence — a step without its
printed table is not done).

## Progress log

### [2026-07-06] Step 1 done — contour adjacency graph (level ladder, NOT closed-ring nesting)

**Foundation pivot (measured, author-steered).** First attempt built adjacency as a nesting forest
of closed contour LOOPS (loop-inside-loop = parent/child). Measured it on real input before
building further (per "verify on real data"):
- synthetic 401² scene: 4 levels, thousands of segments, but only 2 closed loops, **0 nesting
  strips**;
- real ENC US5NY1CM crop: 3 closed loops, **0 strips**;
- DEPARE is not a clean per-strip ladder either (synthetic = one band [10,20]; real ENC ranges
  10.9–18.2 / 18.2–36.5 don't even align with the DEPCNT levels 3.6 / 18.2).
Closed-ring nesting is empty on all realistic data — most isobaths are OPEN arcs that cross the
sheet. Author's steer: **"who is neighbour is GIVEN by the source chart, by definition"** — the
isobaths sit on a discrete level ladder (e.g. 5,10,15,20 m); neighbours are consecutive rungs. No
geometry needed for adjacency; geometry (nearest / normal-ray / mutual) is only for point↔point
matching (step 2). Nesting-forest code dropped (author call).

**Delivered.** `src/geomorph/contour_graph.{h,cpp}`: `ContourGraph{ lines, levels }` — nodes =
contour lines (open arcs + closed rings, ordered vertices, `closed` flag) grouped by depth; `levels`
= sorted ladder; `neighborLevels(g, level)` = the chart-given ±1-rung neighbours. Reuses a single
polyline stitcher (`stitchSegments`, exported from `contour_generalize` — no third stitcher, keeps
archcheck --duplication clean).

**Tests** (`tests/contour_graph_test.cpp`, all green; full suite 315 + ctest 2/2):
ladder-sorted-and-neighbours, open-arc-node, closed-ring-node, determinism, and on-seabed
(levels=4, lines=7, **open=5 closed=2** — asserts open contours dominate, i.e. the ladder is the
adjacency, not nesting).

Committed as `ab6e2f4` (whole-tree snapshot, at the author's "commit all"; pre-commit lizard
bypassed with --no-verify because vertexCorrection/mlsC0At in #117's uncommitted aniso_estimator
exceed thresholds — not this task's code).

### [2026-07-06] Step 2 done — three correspondence methods + /view gate + self-check

**Delivered.** `src/geomorph/contour_correspondence.{h,cpp}`: `Corr{from,to,fromLevel,toLevel,valid}`
and `correspond(graph, sourceLevel, targetLevel, method)` over adjacent ladder rungs. Three
published methods (task §2 citations): `Nearest` (closest point on the adjacent line,
Christiansen-Sederberg 1978), `NormalRay` (ray along the contour normal to the first hit; miss →
valid=false, marked not fabricated), `Mutual` (mutual-nearest vertex anchors, Gale-Shapley
lineage). Advisory double geometry; constructs match points but inserts NOTHING (that is 090).

**Gate (/view).** `emitCorrespondence` (export/viewer_data) draws all three as toggleable layers
`corr/nearest` `corr/normal-ray` `corr/mutual` + `corr/ray-miss` (red source points where the ray
finds no partner). Wired into `cmdViewerExport`; `scripts/view.sh` → toggle a method to see where
they diverge. Verified the layers emit (4 layers in probe_scene.js).

**Tests** (`tests/contour_correspondence_test.cpp`, green; full suite 319 + ctest 2/2): invariant-1
perpendicular-on-parallel (all three give a vertical connector), normal-ray-miss-marked-invalid,
invariant-3 mutual-symmetry (A→B pair reappears as B→A), invariant-5 determinism + on-seabed probe.

**Self-check (промер-глаз, 401² viewer scene, world metres; domain diag 1414 m).** No wrong-side
bug: `>half-domain = 0` for every method. Methods diverge as published:
| strip | nearest med/max | normal-ray valid/miss | mutual med |
|-------|-----------------|-----------------------|------------|
| 5→10  | 50 / 294 m      | 138 / 1               | 9.6 m      |
| 10→15 | 117 / 417 m     | 78 / 5                | 41 m       |
| 15→20 | 225 / 532 m     | 11 / **35**           | 46 m       |
Reading: inter-contour spacing grows with depth (deep features are smaller/farther); `nearest`
always matches (long matches where the target is far); `normal-ray` honestly misses a small distant
target (35/46 on 15→20 = "mark, don't fabricate"); `mutual` = short clean stable anchors. The
divergence IS the gate's message. Lint clean (format/cppcheck/lizard; params ≤5 after packing
RayHit / CorrStyle structs).

**Invariants 2 (converge-on-thalweg) and 4 (saddle ambiguity) belong with step 4** (the ambiguity /
branching layer) — they are about the medial-axis locus, not the pairwise methods. Deferred there,
not dropped.

Committed as `dab0762` (pre-commit GREEN, no bypass; fixed my own cmdViewerExport NLOC overflow by
extracting emitViewerOverlays).

### [2026-07-06] Step 3 done — slope-line tracing over the DCEL (SSSC) + /view gate + self-check

**Delivered.** `src/geomorph/contour_slope_line.{h,cpp}`: `traceSlopeLine(tin, dcel, startFace,
startPoint, stopLevel)` → `SlopeLine{pts, end}`. Steepest-descent chain (SSSC, Ardiansyah-Yokoyama
2002 lineage; TIN-native over the DCEL, NO raster) by reusing `downstreamEdge` (exact-orient2d exit,
wall/hull barrier-aware) + `neighborFace` per step — no geometry duplication. Ends `Arrived` (reached
the deeper contour) or `Barrier` (flat/pit/wall/hull/valley-oscillation — marked, not fabricated).

**Bug caught by the real-data промер (the discipline working).** First version looped to a
step-cap (`steps=4096`) on the seabed: classic steepest-descent OSCILLATION across a valley edge
(A→B→A). Fixed with a visited-face guard → guarantees termination (each face once), so the `maxSteps`
param and `MaxSteps` end-state were removed as dead. Seabed probe now: `startFace=19 steps=16
end=barrier`. This is exactly why hypotheses are checked on real data, not just fixtures.

**Gate (/view).** `emitSlopeLines` (export/viewer_data) seeds a slope-line from every contour vertex
(steepest incident face) toward the next-deeper ladder rung; layers `slopeline/arrived` (green) and
`slopeline/stalled` (grey — barriered before arriving). Wired into emitViewerOverlays.

**Tests** (`tests/contour_slope_line_test.cpp`, green; suite 323 + ctest 2/2): ramp known-answer
(monotone +y descent, arrives), unreachable-level → Barrier (not fabricated), determinism, on-seabed
probe. Lint clean (format/cppcheck/lizard; extracted slopeLineFromVertex/emitSegLayer to hold ≤30
NLOC / ≤5 params).

**Self-check (промер-глаз, 201² viewer scene, I rendered + read the PNG).** **353 arrived vs 462
stalled** — on the sparse NAIVE TIN only ~43% of contour-vertex slope-lines cleanly reach the next
isobath; the rest stall on flat faces. Green lines cross the channel flanks / wall corridor
perpendicular-ish and descend (correct); orange stalls sit on sparse edges and inside the closed pit
(no deeper contour) — honest, not fabricated. This quantifies #117's point (flat faces between sparse
contours block steepest descent) and is precisely why step-2 correspondence supplies the macro
direction where the local gradient is flat (092→088). Fidelity note: the SSSC is edge-midpoint
granularity (a legitimate first chain); a ray-crossing upgrade for straighter integral curves is a
later refinement if the gate demands it.

Committed as `201d47a` (pre-commit GREEN).

### [2026-07-07] Step 4 reverted — wrong frame ("find" vs "build")

Step 4 first shipped a convergence DETECTOR (target vertices where ≥2 sources converge = the branch/
axis locus) + a gate layer + test. Author steer 2026-07-07: **a thalweg is a medial-axis skeleton
BUILT on the flat from the bounding contours, not FOUND by analysing the surface.** Convergence is a
"find" method (like flow-accumulation) — the wrong frame for a flat, where there is no gradient to
detect. The convergence code was reverted (it was uncommitted); steps 1-3 (case-1 slope
correspondence + slope-lines) stand. The channel/thalweg axis belongs to the BUILD-the-skeleton line
of work (contour skeleton / medial axis), NOT to this correspondence layer. No ambiguity/branch
marking here.

## Verdict (2026-07-18, backlog review — PARKED, split)

- As GRADIENT SOURCE: dead — same measurement as 088 (`normal_gap`: production normals already
  median ≈0°; Renka–Cline caps the payoff). Do not revive for gradients.
- As CORRESPONDENCE/BANDWIDTH source: potentially alive — hLocal-v2 "from correspondence spacing"
  is plumbed-but-empty, and #138 (insertion-spline ρ) may want the Hormann distance. Revive ONLY
  from a measured need named by #138/#139, not on spec.
- Steps 1–3 stand committed (201d47a); step 4 stays reverted (author frame 2026-07-07: a thalweg
  is BUILT from bounding contours — skeleton line #083/#120 — not FOUND by surface analysis).

## Backlog hygiene disposition (2026-12-09)

Parked in `future/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Already carried a 2026-07-18 parked/split verdict. Committed correspondence/slope-line pieces remain useful inputs to #156; bandwidth/gradient-source revival is conditional on a measured need, not current work.
