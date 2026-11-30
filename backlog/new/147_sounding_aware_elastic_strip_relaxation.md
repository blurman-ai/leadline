# 147 — Sounding-aware elastic strip relaxation (provenance + coastline barrier + bracket clamp)

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE / CDT
- Complexity: medium-hard — adds lightweight `Original` vs `Inserted` vertex provenance, coastline/wall barrier in TIN neighbor walks, and a deterministic Jacobi/screened-Laplace height relaxation module `src/interpolate/strip_relax.{h,cpp}` + tests.
- Depends on: 145, 146
- Blocks: 148
- Status: new

> **Master context:** read [docs/STRIP_DENSIFY_PLAN.md](../../docs/STRIP_DENSIFY_PLAN.md) first.
> Absorbs and closes [#115](../completed/115_vertex_provenance_for_insertion.md) (provenance),
> [#130](../completed/130_mls_stencil_crosses_coastline.md) (coastline barrier), and
> [#136](../completed/136_normals_frozen_at_source_isobath.md) (inserted points on elastic).

---

## 1. Goal

In `#146`, inserted strip vertices get their height purely from the bounding contours `(L1, L2)`. On real
charts (see `#091` / `#123` logs), pure contour profiles fail wherever **point soundings (`SOUNDG`)** sit
inside the strip encoding local shoals, troughs, or slope inflections — and unconstrained neighborhood
stencils fail near shore by walking across the level-0 coastline onto land (`#130`).

This task reconciles contour-strip geometry with point soundings cleanly on the TIN:

1. **Vertex provenance (`Original` vs `Inserted`):** explicitly track which TIN vertices came from the
   source chart (`Original`: contour, sounding, wall — **pinned forever**) vs which were added by
   refinement (`Inserted`: **free `z` within bracket**). Ensure viewer/diagnostic helpers that assume
   source vertices (e.g. `emitExtremaSoundings` in `src/export/viewer_data.cpp` if touched, or strip
   diagnostics) can query provenance rather than mistaking an inserted node for a chart sounding.
2. **Coastline & wall barrier:** build a reusable DCEL edge-barrier predicate blocking both `wall` edges
   and level-0 coastline (`COALNE` / `z <= 0` land boundary) constrained edges so water-side smoothing or
   stencil walks never pull land elevations (`z <= 0`) into water depths (`#130`).
3. **Deterministic "elastic" height relaxation (`src/interpolate/strip_relax.{h,cpp}`):**
   - Pin all `Original` vertices (`z` immutable, `0.000` change) — this includes both source contours
     AND interior `SOUNDG` soundings!
   - Allow `Inserted` vertices to relax over the barrier-guarded TIN 1-ring (balancing TIN neighbor
     smoothness — e.g. cotangent / inverse-distance / uniform graph Laplacian — with a gentle tether to
     their `#146` strip-profile prior `z_prior`), **clamped at every step to their `[L1, L2]` chart
     bracket**.
   - Use synchronous double-buffered (Jacobi-style) updates in fixed vertex-index order so the result is
     **100% order-independent and byte-deterministic**.

---

## 2. Why this works (and avoids past dead ends)

- **Near an interior sounding `SOUNDG`:** the sounding is an `Original` TIN vertex pinned at its true
  charted depth `z_snd`. Neighboring `Inserted` vertices feel its pull through TIN edges and bend the
  local surface smoothly toward `z_snd`, so intermediate isobaths wrap naturally around the sounding
  instead of ignoring it (fixing pure HSS) or tearing across face boundaries (fixing face-switched MLS
  "confetti").
- **Far from soundings (pure curved contour strip):** both `Original` contours and the strip-profile prior
  agree, so `#146`'s smooth curved-bend recovery is preserved.
- **No order-dependence & no stencil self-poisoning:** simultaneous relaxation over pinned `Original`
  anchors eliminates sequential insertion hysteresis.

---

## 3. Freedom for the executor

- **Provenance representation:** keep it minimal and non-invasive (e.g. `std::vector<VertexOrigin>` or
  `originalCount` on `CdtInput` / `TinField` / a small companion struct — check call sites so you don't
  trigger unnecessary churn across unrelated tools).
- **Relaxation weights & iterations:** choose a simple, transparent formula (for instance, synchronous
  screened Laplacian `z_next = (1 - alpha) * z_laplace + alpha * z_prior` with `alpha` either small
  constant or decaying with distance to nearest sounding, over ~15–30 iterations). Use `#145`'s triptych
  on `curvy` (with interior soundings) and on a real S-57 chart hold-out to tune `alpha` / edge weights so
  neither sounding pull nor contour-bend smoothness is lost.
- Also apply the coastline/land (`z <= 0` / level-0 coastline constraint) barrier to `kRingNodes` in
  `src/interpolate/aniso_estimator.cpp` when `blockWalls=true` (closing `#130` cleanly — verify with
  `point_lab v2 --at 198 200` and `worst_cell v2 5 5` that `range=[-7.00, ...]` disappears and existing
  `ctest` stays green; if any legacy test explicitly expects land-in-stencil, report it in §5).

---

## 4. Verification (`Промер`) & Definition of Done

- **Invariant tests (`tests/strip_relax_test.cpp`, registered in `CMakeLists.txt`):**
  1. `originals_pinned_exact`: after relaxation, every `Original` vertex (contours + soundings + walls) is
     bit-for-bit unchanged (`max |dz_orig| == 0.0`).
  2. `bracket_preserved`: every `Inserted` vertex stays within its `[L1, L2]` strip bracket (`0`
     violations).
  3. `sounding_influence`: on a strip `[10, 20]` containing an interior sounding `z = 12.0` off-center,
     relaxation moves nearby `Inserted` vertices significantly closer to `12.0` than unrelaxed `#146`,
     while keeping `dihedralMeanDeg` smooth (no single-vertex spike pyramid when enough strip nodes
     surround it).
  4. `coastline_barrier_blocks_land`: on a scene with backshore land (`z < 0`) across a level-0 constrained
     coastline, water-side relaxed vertices are completely unaffected by changing land elevations (`0.0`
     leakage).
  5. `order_and_run_determinism`: two runs (and permuted order of `Inserted` vertices in input, if easy to
     test) yield identical converged depths.
- **Benchmark & visual check (`strip_lab` + triptych PNG in `gates/`):**
  - Compare `Naive P1` vs `#146 (strip_refine)` vs `#147 (strip_refine + strip_relax)` on:
    1) `curvy` scene with interior soundings;
    2) real S-57 chart hold-out (`enc_us5ny1cm_sub.chart` and/or `data/enc/US409860.chart`), reporting both
       **held-out contour deviation** and **held-out sounding error** (if soundings are also folded out as
       in `#124`), plus `isoStats` and free-edge dihedral.
- **Quality gates:** full `ctest` green; `scripts/lint.sh` clean (`NLOC <= 30`, `CCN <= 15`, `args <= 5`).

---

## 5. Session log (executor fills)

| # | scene / chart | variant (naive / #146 / #147) | contour offset mean / p95 / max (m) | sounding err (if held out) | wrinkle dihMean / isoStats | notes |
|---|---|---|---|---|---|---|
|   |               |                               |                                     |                            |                            |       |
