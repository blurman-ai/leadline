# 057 — Surface self-test: find spikes and creases; crease on non-source edge = artifact

> ✅ **DONE 2026-07-02.** Shipped & committed (b66a5e7): `src/validate/surface_diag.{h,cpp}` (C0 height-jump
> + C1 dihedral crease ruler + sliver/spike counts), `tests/surface_diag_test.cpp`. Used as the crease/spike
> acceptance metric for #055 and #058. Note: the `geomorphBadFolds>0` expectation was later **relaxed by #096**
> (0 bad folds can be an improvement, not a failure). Diagnose: run the test — folds/slivers printed to stderr.

- Stage: 4 (geomorphology / validation)
- Module: VALIDATE / GEOMORPH
- Complexity: medium
- Depends on: 020 (TIN surface), 024 (`faceSlope`), 054 (`geomorphDepthAt`, `WallField`)
- Blocks: honest verification of 055 (per-vertex blending) and diagonal flip (data-dependent)
- Related: 055 (creases), data-dependent triangulation (DECISIONS 2026-06-21)

## Why (read first)

In viewer eye sees "wrinkles throughout and sharp narrow triangles", but **eye is not proof**.
Need tool that **measures this numerically**, else can't say if better after fix.
This is project's skeptic-pass in code: "what you can't measure — not done".

**Key correctness criterion (author's idea, exact):** surface crease on **source**
(constrained — contour/wall) edge is **legal** (break is physical: wall vertical fault, contour brow).
Crease on **non-source (free)** edge is **artifact** of rebuild method (per-face increment doesn't converge at joint).
So: number of creases on free edges = wrinkle measure; fix goal — reduce to zero, don't touch legal creases on wall/contours.

## What to do

- New module `src/validate/surface_diag.{h,cpp}` (one responsibility: surface quality diagnostics;
  doesn't build geometry, only measures already-built).
- `struct SurfaceDiag` (passive carrier): `faces`, `slivers`, `interiorEdges`, `geomorphBadFolds`
  (jump on free edge — artifact), `geomorphOkFolds` (at constrained/wall — legal),
  `naiveBadFolds` (control: naive C0 → expect 0), `worstGeomorphBadFold` (m).
- **Spikes:** for each face minimum triangle angle; `< minAngle` (deg) → spike. (float-metric
  after CDT fixing, not predicate.)
- **Creases:** for each interior edge (once per edge, by smaller origin) measure surface jump
  between two incident faces at edge point (midpoint): `|z(f1) - z(f2)|`. For
  geomorph (`geomorphDepthAt`) and naive (`baryDepth`, control). Jump `> foldEps` →
  classify by edge flag: `constrained || wall` → ok, else → bad.
- Determinism: same mesh → byte-identical report.
- **Visibility (gate, separate step/later):** export "bad" edges by color to viewer (050/052) —
  so author sees WHERE wrinkles, how they fade after fix. For now numeric report enough.

## Acceptance (DoD)

- **Invariant test** (`tests/surface_diag_test.cpp`, `LL_TEST`):
  - **Naive control:** `naiveBadFolds == 0` (P1 continuous — if not 0, metric itself broken).
  - **Artifact captured:** on current surface `geomorphBadFolds > 0` (wrinkles present — documents
    problem BEFORE fix; becomes regression proving fix when drops to 0).
  - **Legal creases present:** `geomorphOkFolds > 0` (wall — vertical fault — gives legal break on
    its constrained-edge).
  - **Spikes counted:** `slivers` defined and stable; distribution printed to stderr.
  - **Determinism.**
- Skeptic-pass: by hand verify 1–2 edges (free with jump → bad; wall edge with jump → ok).
- (project rule: feature doesn't exist without measurable invariant; colored-edges gate-picture — later.)

## How this will be used

This is **measure for 055 and flip**: after per-vertex blending `geomorphBadFolds` must sharply drop
(wrinkles gone), while `geomorphOkFolds` on wall — stay (legal break preserved). After diagonal flip
(data-dependent) `slivers` should drop. Any outcome — result; if number doesn't drop —
fix doesn't work, visible numerically not by eye.

## Public sources

- Minimum angle / triangle quality as "spike" measure — general-math triangulation measure;
  Delaunay-refinement context: Handbook of Discrete and Computational Geometry, ch. 29; Shewchuk
  (Triangle) — standard, exact citations when entering DECISIONS.
- Crease at edge = slope/height break of P1-surface; "legal only on breakline/constrained" —
  same distinction as 055 (crease by dihedral-angle: X3D/ISO-IEC 19775-1, CGAL, Botsch —
  DECISIONS 2026-06-21).

## Clean-room notes

- Metrics — float AFTER CDT fixing; exact predicates (orient2d/incircle) untouched.
- Task does NOT create new vertices — only measures built surface.
- Logic in C++; export colored edges to viewer (later) — Python/JS only draws.

---

## Log / findings (keep honest, add to bottom)

### 2026-06-21

- **Ready and measuring** (commit b66a5e7). Base: wrinkles = 929, worst = 2.93 m, legal = 520, naive = 0.
- **After C0-fix 055 (hypothesis B):** wrinkles 929 → **8**, worst → 1.90 m, legal 520 → 53 (≈ walls).
  Metric worked as measure — sharp drop visible numerically, not by eye.
- **MAIN FINDING — test measures NOT what is "visible".** `surface_diag` catches HEIGHT jump (C0) at
  edge midpoint. But visible faceted edges — this is SLOPE jump (C1), test does NOT catch it.
  So `geomorphBadFolds → 8` does NOT prove edges disappeared (still visible as slope creases).
  **Next:** add **C1-metric** — angle between reconstructed-surface normals from two edge sides
  (dihedral at midpoint), classify same way (free → bad, wall/breakline → ok). Then
  test becomes measure for C1-fix (PN/Coons) too, not just C0.
- **Residual 8** — likely artifact of integer edge midpoint `(a+b)/2` (odd sum, point slides off edge
  half-cell, "foreign" vertex leaks). Check when adding C1-metric.
- **C1-ruler added** (dihedral angle between two-face surfaces on free edge;
  one-sided gradients by finite-diff, spikes excluded — FD unreliable on them; naive-side
  analytical via `faceSlope`). First measure on analytical seabed: **geomorph mean=2.7° worst=23.5°,
  naive(facets)=0.7°**. IMPORTANT FINDING: current geomorph (C0-MLS) by SLOPE ~4× more creased than
  naive P1 — C0-fix removed HEIGHT steps at cost of SLOPE crease growth, by smoothness naive doesn't lose.
  What C0-metric (8 wrinkles) hid. C1-method goal (Clough-Tocher): geomorph-mean → ~0 (below
  naive 0.7°) with creases at wall/contour preserved. Skeptic: worst first 113° — turned out
  spike artifact (FD on collinear probe), after excluding spikes 23.5°.
