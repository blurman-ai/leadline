# 055 — Surface continuity: edge point insertion and Coons patch considering normals and crease breaks

> ✅ **DONE 2026-07-02 (Part 1 shipped; Part 2 dropped).**
> - **Part 1 (crease-aware C1 continuity) — SHIPPED and is the production default.** `SurfaceMethod::CloughTocher`
>   is the default surface (`src/main.cpp:278`), `src/interpolate/clough_tocher.{h,cpp}`, per-vertex blending,
>   crease-edges by wall-flag + dihedral (Botsch & Kobbelt 2004), `tests/clough_tocher_test.cpp`. Honest
>   analytical crease metric: **CT 0.246° vs naive 0.615° (2.5× smoother)** — see Log. Measured by #057.
> - **Part 2 (Coons-patch stitching) — DROPPED**, superseded by completed **#043** ("Coons does NOT beat P1
>   → redundant"). See the stub in the Part 2 section below.

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE / GEOMORPH / GATES
- Complexity: hard
- Depends on: 020 (TIN surface), 017 (DCEL + wall-flags), 024 (`faceSlope`/`vertexDirections`),
  025 (`planCurvatureAt`), 040 (vertex insertion), 043 (Coons patch), 050/052 (viewer as comparison surface)
- Blocks: — (quality improvement; not on critical path)
- Related: **043** (Coons — section added on continuous stitching), **054** (walls — crease marks
  reused as input for isobath pinning)

## Why (context, read first)

Viewer (050/052) numerically showed: current geomorph layer **breaks at 68% of triangulation edges**
(jumps to 1.44 m), because increment computed **per-face** — neighboring faces give
co-located sub-vertices with different height. Naive (P1) is C0-continuous. So the problem
is not "geomorphology", but that **surface built without considering continuity at joins**.

This is **leadline's own finding** (continuity invariant in viewer). Same task gives:
- **smoothing direction along isobath** by public method — per-vertex quantities + barycentric
  (instead of per-face jumps, removes direction noise at isolines);
- **continuous stitching of neighboring Coons patches** along shared border (Part 2 here + section in 043).

Goal — surface that is **smooth where seabed is smooth**, and **breaks only where break is physical**
(vertical wall, quay, cliff, sharp slope edge).

**Important (smooth ≠ correct):** C0 needed NOT as goal itself. Naive also C0 and no worse —
continuity is **necessary** condition for decent surface, but **not proof of benefit**.
Benefit checked separately, error against truth (see "Verification").

---

## Essence: two types of breaks — distinguish, don't mix

### False breaks (artifact — remove)
Per-face noise on SMOOTH seabed: neighboring faces computed increment differently where seabed is continuous.
These are the 68% of edges. Field and surface should change continuously over TIN.

### True breaks (physics — PRESERVE)
Vertical wall, quay, cliff, sharp slope edge: there normal jumps LEGALLY, surface really breaks in z.
Smooth through them = turn wall into gentle slope (and kill isobath pinning to wall, 054). These breaks
**preserve**.

### Mechanism of distinction — crease-edges
Edge marked as **crease** (continuity barrier) if:
- (a) it is constrained with `wall` flag (wall/quay — already in DCEL, 017), OR
- (b) angle between normals of two neighboring faces exceeds threshold (**dihedral angle / crease detection**
  — public method for feature-preserving mesh processing).

Any blending/smoothing/insertion goes **only through non-crease edges**. Through crease, values on
different sides are independent, break preserved. At vertex on crease/wall — **TWO sets** of values
(normal, direction, z-increment) on different sides, don't mix through barrier (z-double on wall —
exactly what deferred in 020 and done in 054).

> Side benefit: crease-detect by normal angle — this IS detector of "sharp slopes and walls". Marks
> introduced here for continuity **reused in 054** as input for isobath pinning to walls.

> **STOP-FLAG (clean-room).** Specific dihedral-angle threshold and "steep drop at wall" needs
> public citation (CLAUDE.md §1) — without it calibrated as own solution in DECISIONS. In file
> `GEOMORPHOLOGY_METHODS.md` crease/dihedral-detection not present — find public source
> (feature-preserving mesh processing), enter in §14 and DECISIONS before code. No source → stop.

---

## Part 1. Continuity at edge / face point insertion

When new sub-vertex added to surface (on edge or inside face, 040), its height and
local form must be agreed with NEIGHBORS through shared edge — else jump at joint.

- **Per-vertex quantities instead of per-face — key.** Currently normal/gradient taken per-face (`faceSlope`),
  hence jumps. Move to **per-vertex** (direction, coherence, normal, blend weight) and at point q
  mix them **barcentrically** from three face vertices. Shared vertices → shared values on edge → C0.
  `vertexDirections` (`af.dirs`, `{theta, coherence}`) already gives per-vertex direction/coherence —
  **reuse, don't duplicate**.
- **C1 (tangent smoothness, no creases) — public foundation already in file §9.** If vertex normals not enough for C1,
  need vertex gradients/tangents. Candidates with sources:
  - **Sibson C1** `I1(x)=Σλ_i(z_i+½g_iᵀ(x−p_i))` — gradient-blend, quadratic precision (§9.3);
  - **Clough-Tocher (reduced HCT) C1 over CDT** (§9.4) — truly C1, 10 DOF/patch;
  - **Farin BB-cubic** (Bobach & Umlauf 2006) — truly C1.
  Pick one, justify in DECISIONS. (§9.7: **C1-cubic can exceed [min,max] at walls** →
  bracket-clamp mandatory, see below.)
- **Sign trap (don't step):** structure direction θ — this is **UNSIGNED AXIS, period π**, not
  vector. Don't barycentrally mix angle itself (θ and θ+180° = one axis → average gives garbage on turn),
  but **(cos2θ, sin2θ)** component-wise (or tensor), then extract direction. Else at joints where
  direction turns, you get new twists. (Same trick already in `anisotropy`.)
- **Clamp — separate break source.** min/max non-smooth; clamp to range [lo,hi] of OWN face
  not fixed by barycentric. Solve separately: clamp to common **vertex** range, not per-face.
- Through crease-edges barycentric does NOT go — break is legal there.
- **Invariant:** at original vertices z exact (originals-exact); at shared non-crease edge two neighboring
  faces give matching height (C0) — jump < eps; bracket holds.

## Part 2. Coons patch — continuous stitching — ❌ DROPPED (superseded by #043)

**Not implemented — intentionally dropped 2026-07-02.** Completed **#043** already tested Coons patch as the
face interpolant and found it does **not** beat P1 (redundant vs the shipped Clough-Tocher Part 1). Building
continuous Coons-patch stitching on top would add machinery for a method already shown not to earn its keep.
The C1 continuity goal is met by Part 1 (Clough-Tocher). Original plan kept in git history if ever revisited.

---

## Verification (mandatory, else fix pointless)

- **Continuity-test (as in viewer):** at non-crease face joints height jump < eps (was 68% /
  1.44 m → should become like naive, ~float-noise). On crease-edges break **PRESERVED** (wall stayed
  vertical — check NOT smoothed).
- **Smooth ≠ correct:** after continuity fix MUST re-measure error against truth
  (shape-metric / per-region, same validator that found geomorph loss — 038). C0 removes
  render artifact, doesn't prove benefit. Honest outcomes: (a) became smooth and closer to truth — good;
  (b) became smooth but not closer — means directed smoothing shouldn't beat P1 on smooth seabed
  (seen before), value in data reconstruction (051/054). Any outcome — result, don't tune parameters for number
  (stop-flag §13.30 / DECISIONS 2026-06-20).
- **Viewer (050/052):** show joints before/after, **crease-edges separate color**, and that wall stayed
  cliff while smooth seabed became smooth. Toggle naive/improvement.

## Acceptance (DoD)

- **Gate contribution:** slice/layer in viewer before-after; crease separate color; honest table
  RMSE per-region (continuity-fix vs naive vs truth).
- **Invariant tests** (`tests/continuity_test.cpp`, `LL_TEST`):
  - *C0 at non-crease edge*: height jump between adjacent faces < eps.
  - *Crease preserved*: at wall/dihedral-crease edge break NOT smoothed (wall vertical).
  - *originals-exact* + *bracket* + *determinism*.
- (project rule: stage does not exist without gate picture AND invariant test)

## Public sources

- **C1-interpolation over triangulation:** `GEOMORPHOLOGY_METHODS.md` §9 (Sibson 1981 C1; Clough & Tocher
  1965; Farin 2002; Bobach & Umlauf 2006 — all verified in §9.5).
- **Coons / stitching:** §14.3, §9.5 (Coons 1967; Farin 2002; C1 triangular Coons — PLOS One 2020,
  DOI:10.1371/journal.pone.0231617).
- **Crease detection by dihedral-angle — RESOLVED 2026-06-27:** **Botsch & Kobbelt (2004), Proc. SGP,
  DOI 10.1145/1057432.1057457** (+ book *Polygon Mesh Processing* 2010, ISBN 9781568814261). Threshold
  value = own calibration (DECISIONS 2026-06-21).
- **Continuous C1 stitching of Coons/Bezier patches** (cross-boundary derivatives) — **RESOLVED
  2026-06-27:** **Farin (2002), *Curves and Surfaces for CAGD* 5th ed., ISBN 9781558607378, Ch.20+22**
  and **Du & Schmitt (1990), *CAD* 22(9):556-573, DOI 10.1016/0010-4485(90)90041-A**. (Do NOT cite
  Coons 1967 for stitching.) See DECISIONS 2026-06-27.

## Scope

- Build on built (`Dcel` + wall-flags, `vertexDirections`/`af.dirs`, `faceSlope`,
  `planCurvatureAt`, `local_quad`, `sampleDepth`, `contour_tin`) **without duplication**.
- Open/Closed: new code — separate file + 1 registration line; core `cdt`/`dcel`/`predicates` untouched.
- Every non-trivial method — public source (C1-interpolation, crease detection, Coons stitching).
  No source → **stop-flag**.
- Per-commit limits; test at each step; determinism; every commit green.
- Maintain invariants: originals-exact, bracket, wall = DCEL adjacency barrier.

## First action for agent

1. **Web search (before code):** how to make C1-continuous interpolation over triangulation accounting for
   vertex normals/gradients (sanity-check to §9), and how to continuously stitch neighboring Coons patches
   (cross-boundary derivatives), and how to detect creases by dihedral-angle. Gather 2–3 public methods with
   sources, propose choice in **DECISIONS**, enter crease-source in §14.
2. Introduce **crease-edges** (wall-flag + dihedral-threshold) as continuity barriers + test.
3. Part 1 (continuous insertion by per-vertex quantities) and Part 2 (Coons stitching), small green
   commits, with continuity-test and re-measure against truth.

**Agree plan after step 1, before coding.**

---

## Log (what verified / what rejected) — keep honest, add to bottom

### 2026-06-21

- **057 (self-test) ready** (commit b66a5e7) — measures spikes and creases numerically. Base BEFORE fix:
  wrinkles (free edges) = **929**, worst = **2.93 m**; legal (wall/contour) = **520**;
  naive (control) = **0**.

- **Hypothesis A — continuous per-vertex STEER (direction/coherence only): REJECTED.**
  Made direction and anisotropy continuous by vertices, left neighbor set per-face.
  Measure: 929 → **882** (−5%). Nearly zero. Conclusion: wrinkles grow **not** from direction, but from
  per-face **neighbor set** (k-ring seeded by three face angles; neighbor has different third angle →
  different cloud → different fit → jump). Rolled back.

- **Hypothesis B — per-vertex MLS-correction, blended barycentrally: PARTIAL (gave C0, not C1).**
  Each of 3 face vertices gives own correction (cloud `kRing` from ONE vertex, own steer from
  `af.dirs[v]`), blend by barycentric q. Measure: wrinkles 929 → **8**, worst 2.93 → **1.90 m**;
  "legal" 520 → **53 ≈ only walls** (contour-edges — NOT breakline — became smooth passages,
  and this is **correct**). Tests 86/0. **BUT:** this is **C0** (height step gone), **not C1** — slope
  at edge still jumps → **free edges still visible as faceted creases**. Closed hole,
  didn't remove faceting. Code in tree (`aniso_estimator.cpp`), **not committed** — decide: keep
  as step to C1 or roll back and aim directly at C1-patch.

- **Finding about test itself (→ entered in 057):** `surface_diag` measures only **C0** (HEIGHT jump in
  edge midpoint), **not C1** (SLOPE jump). So "8" does NOT mean "edges invisible". Need
  C1/dihedral-metric, else test is not measure for C1-fix.

- **Open — C1 across free edges preserving breakline.** Launched deep-research
  `wcip5tyne` (public sources, clean-room): curved PN triangles (Vlachos 2001), Phong
  tessellation (Boubekeur & Alexa 2008), Coons/Gregory, sharp-edge preservation. Result → in
  DECISIONS + `GEOMORPHOLOGY_METHODS.md` §9.8, **pick method**. PN/Phong rejected (only C0 +
  move xy); selected **Clough-Tocher reduced-HCT** (true C1 over heightfield).

- **C1-ruler added** (dihedral angle on free edge, spikes excluded). Method comparison on
  analytical seabed (free edges, mean dihedral angle; smaller = smoother):
  | method | C1 free-dihedral mean | worst | C0-wrinkles |
  |---|---|---|---|
  | naive P1 (baseline) | **0.68°** | — | 0 |
  | MlsC0 | 2.71° | 23.5° | 8 |
  | TangentBlend (Σλ(z+g·Δ)) | 5.24° | 40.5° | 8 |
  | **Clough-Tocher** (true C1) | 3.42° | 23.5° | 8 |

  **Finding (for article):** ALL upscale methods make surface BY SLOPE not smoother than naive P1
  (0.68°) — on smooth densely-triangulated seabed P1 nearly optimal (echo of RMSE finding,
  TIMELOG 2026-06-21 §7). Even **true C1 (Clough-Tocher)** doesn't win: its C1-advantage
  (removed slope crease at edge) — higher-order effect and drowns in REAL seabed curvature, which
  finite-difference metric catches equally; plus crude per-vertex gradients give CT slight overshoot
  ("extraneous creases", warned also PN-paper). CT correct by construction (linear precision
  1e-11, vertex interpolation exact, Kosinka/Speleers/Farin formulas), available as method choice, but
  measurable smoothness benefit on this data NOT given. **Smoothest and most accurate — naive P1 itself.**

  Open for future (if return to C1): (1) better per-vertex gradients (weighted LS-plane over
  1-ring instead of area average) — remove CT overshoot; (2) analytical C1-test (compare
  cubic gradient across edge at limit) to prove C1 numerically, not just by construction.

- **CORRECTION (important, author caught error).** Conclusion "naive smoothest, CT doesn't help" was
  **WRONG** — this is artifact of bad metric. C1-ruler measured gradient **by finite-difference 25%
  into face**: on flat naive probe clean, on CURVED CT it catches also curvature (smoothing itself!) and
  writes it into "crease" → CT penalty exactly for what it's needed. Comparison was unfair. Implemented
  **analytical gradient CT** (`cloughTocherGradAt`) and re-measured honestly — true slope crease
  AT edge (angle between CT gradients from two faces at edge midpoint):

  | crease metric on free edge | naive (facets) | Clough-Tocher |
  |---|---|---|
  | finite-difference 25%-in (curved, penalizes curvature) | 0.68° | 3.42° ❌ artifact |
  | **analytical gradient at edge (honest)** | **0.615°** | **0.246°** ✅ |

  By honest metric **CT 2.5× smoother than naive** — upscale removes facet crease, as should.
  Confirmed by minimal demo (10m square, diagonals 5/7, vertical normals,
  `tools/ct_square_demo` + `plot_ct_demo.py`): naive — sharp V along diagonal, CT — smooth.
  Lesson: finite-difference smoothness metric biased toward flat P1; for C1-methods measure
  true crease by analytical gradient. Metric 057 (finite-diff dihedral) — with this caveat.
