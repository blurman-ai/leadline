# 146 — Strip-aware TIN densification on curved slopes (flat-ear skeleton + profile depth)

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE / GEOMORPH
- Complexity: medium-hard — new `src/interpolate/strip_refine.{h,cpp}` + `tests/strip_refine_test.cpp`, integrating `skeleton.h`, `hormann_profile.h`, and `cdt.h` while keeping exact integer predicates, `movedSourceVertices == 0`, and `bracketViolations == 0`.
- Depends on: 145
- Blocks: 147, 148
- Status: new

> **Master context:** read [docs/STRIP_DENSIFY_PLAN.md](../../docs/STRIP_DENSIFY_PLAN.md) first.
> Use `#145`'s `strip_lab` + triptych plots as your primary eye on every iteration.

---

## 1. Goal

Replace `refine.cpp`'s planar `centroid + baryDepth` (which skips flat faces and leaves P1 triangles
unmoved) with a **strip-aware TIN vertex generator** (`src/interpolate/strip_refine.{h,cpp}`) designed for
general curved slopes between adjacent source contours `(L1, L2)`:

1. **Break flat contour-bend "ears" (`L1-L1-L1` faces):** on headlands and embayments, Delaunay connects
   vertices of the *same* curved contour across the bend, creating flat triangles (`isFlatFace`) that cause
   large chord sag and zero out vertex gradients. Place interior Steiner vertices inside these pockets (e.g.
   using chordal medial-axis points from `contourSkeleton` in `src/geomorph/skeleton.h` or safe interior
   points) so the TIN bends smoothly into the headland/embayment instead of bridging across it.
2. **Densify coarse spanning triangles (`L1-L2`):** subdivide large cross-strip triangles whose edges or
   spans bridge wide gaps between `L1` and `L2`.
3. **Assign strip-consistent heights `z`:** compute initial `z` for inserted vertices from their relative
   position between `L1` and `L2` (`hormannAt` in `src/interpolate/hormann_profile.h` — test linear
   distance ratio `d1 / (d1 + d2)` first, then compare C1 `eq. 4/5` where adjacent rungs exist), strictly
   clamped inside `(L1, L2)`.

---

## 2. Critical constraints & known traps (read before coding)

1. **NO synthetic constrained edges:** inserted points are **free integer-grid vertices** appended to
   `CdtInput::nodes` + `CdtInput::depth`, never added to `CdtInput::constraints`.
2. **Avoid creating new artificial flat plateaus:** if three adjacent inserted points all receive the exact
   same constant depth `L_mid`, CDT will form a flat `L_mid-L_mid-L_mid` triangle! Because inserted points
   are placed at varying positions across the strip/skeleton and receive continuous depths `z ∈ (L1, L2)`
   strictly inside the open interval `(L1 + eps, L2 - eps)` (when `L1 < L2`), extracted intermediate
   isobaths slice cleanly without flat-face degeneracy.
3. **Flat-ear pocket polarity on bends:** a flat pocket bounded on one side by contour `L1` and open across
   an interior chord toward contour `L2` transitions toward `L2` (so its interior lies strictly between
   `L1` and `L2`, NOT outside the bracket). Verify polarity on both a convex headland and a concave
   embayment using `#145`'s cross-strip section! (Closed single-contour summit/pit loops with no second
   contour rung are a separate bank/pit case — skip or leave untouched if unbounded unless anchored.)
4. **Integer grid safety:** snap candidate `Point{x, y}` to integer grid coordinates, deduplicate against
   existing node keys (and maintain a sensible minimum spacing in world metres so vertices never cluster
   into slivers), and verify containment before insertion (`locateFace` / `strictlyInsideFace` or safe
   interior check away from constrained segments).

---

## 3. Freedom for the executor

- You have **freedom on candidate selection & spacing**: e.g., thinned `skeletonPolylines` vertices vs
  midpoints of long interior TIN edges/centroids, number of refinement passes (1–3 passes), and minimum
  spacing relative to local strip width.
- You have **freedom on linear vs C1 Hormann profile**: measure both on `strip_lab curvy` and on a real
  chart hold-out (`#145`). If C1 `eq. 5` overshoots near open contour ends on real charts while linear
  `hormannAt().lin` is clean and robust, prefer the cleaner one (or blend safely to linear when outer rungs
  are missing/far) and document the numbers.
- Note: handling interior point soundings (`SOUNDG`) that contradict the pure contour profile is **#147**'s
  dedicated job — in `#146`, focus on clean strip geometry and ensure existing sounding vertices remain
  exact and uncorrupted.

---

## 4. Verification (`Промер`) & Definition of Done

- **Invariant tests (`tests/strip_refine_test.cpp`, registered in `CMakeLists.txt`):**
  1. `originals-exact`: `diffSnapshots` (or direct vertex check) confirms 100% of original chart nodes are
     present with `0.0` depth delta (`movedSourceVertices` empty, `maxZDelta == 0.0`).
  2. `bracket`: every inserted vertex has `z` strictly within its bounding chart interval `[L1, L2]`
     (`bracketViolations == 0`).
  3. `curved_bend_recovery`: on `#145`'s `curvy` slope (sounding-free bend), reconstructed `L_mid` plan-view
     deviation (`mean` and `max` in the bracketed strip) is measurably smaller than Naive P1, and flat-face
     count along the strip bend decreases.
  4. `determinism`: two runs produce byte-identical node sets and depths.
- **Benchmark & visual check (`strip_lab` + triptych PNG in `gates/`):**
  - Run `strip_lab curvy` and `strip_lab --chart <real_chart>` before (Naive P1) vs after (`strip_refine`).
  - Inspect the 3-panel triptych on both a headland and an embayment: confirm `TIN after` bends smoothly
    between `L1` and `L2`, intermediate isobath `L_mid` tracks the curve without "confetti" fragmentation
    (`isoStats` components/tiny islands not exploding), and report honest real-chart numbers (including
    where soundings inside the strip pull against pure contour interpolation, motivating `#147`).
- **Quality gates:** full `ctest` green; `scripts/lint.sh` clean (`NLOC <= 30`, `CCN <= 15`, `args <= 5`).

---

## 5. Session log (executor fills)

| # | scene / chart | variant (naive / lin / c1) | inserted pts | bracketed offset mean / p95 / max (m) | isoStats (comp / turnDeg) | notes |
|---|---|---|---|---|---|---|
|   |               |                            |              |                                       |                           |       |
