# 147 — Sounding-aware elastic strip relaxation (provenance + coastline barrier + bracket clamp)

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE / CDT
- Complexity: medium-hard — adds lightweight `Original` vs `Inserted` vertex provenance, coastline/wall barrier in TIN neighbor walks, and a deterministic Jacobi/screened-Laplace height relaxation module `src/interpolate/strip_relax.{h,cpp}` + tests.
- Depends on: 145, 146
- Blocks: 148
- Status: completed 2026-11-30 (GLM strip-track run; uncommitted — author review pending)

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

Filled 2026-11-30 by the GLM strip-track run. Bracketed curvy populations (sample step 10 m, holdout 10):
recon bracketed `n`, mean/p95/max in m; `dihMean` = `surfaceDiagnostics().naiveFreeDihedralMeanDeg` on the P1 surface.

| # | scene / chart | variant (naive / #146 / #147) | contour offset mean / p95 / max (m) | sounding err (if held out) | wrinkle dihMean / isoStats | notes |
|---|---|---|---|---|---|---|
| 1 | curvy (holdout 10, L1/L2 = 5/15, 40 interior soundings) | naive P1 | 46.7126 / 100.8252 / 102.6540 (n=117); ref 54.1947 | n/a — soundings charted, no fold-out bench in this track | 0.1918 (before) / iso 1 comp, turn 11.4524° | #145 baseline |
| 2 | curvy | #146 strip_refine (42 Steiner, prior z) | 45.5793 / 97.4731 / 98.8263 (n=131); ref 50.5349 | n/a | 0.0990 / 1 comp, turn 3.9879° | #146 accepted state |
| 3 | curvy | **#147 strip_refine + strip_relax** (alphaNear 0.30, range 0.65·link = 99.7 m, 24 Jacobi sweeps) | **45.5589 / 97.4731 / 98.8263** (n=131); ref **50.5200** | synthetic fold-out: with the interior SOUNDG withheld the surface at its position is 3.0000 m off (== #146: no fabricated pull from absent data, alpha→1); with it charted, nearby inserted dev-to-12 improves 3.1665→2.9809 (`strip_relax_sounding_influence`) | 0.1027 / 1 comp, turn 3.9112° | RELAX relaxed=8 pinned=56 no_bracket=0 violations=0 max_shift=0.1212 m; monotone ladder naive → #146 → #147 on both populations |
| 4 | curvy CROSS-sections vs truth (`--at 280 330` bank, `--at 720 650` embayment) | #147 | bank rms 1.1133→1.0794 (max 2.0159→1.9873); embayment rms 0.9118→**0.7819** (max 1.7952→**1.6046**) | — | — | identical to #146 at these two sections: the 8 relaxed Steiner points sit near soundings away from both section lines; relaxation must not disturb contour-bend recovery — verified |
| 5 | real fixture `enc_us5ny1cm_sub.chart` (bench path, holdout 18.2) | #147 | unbracketed n=277: 6410.728 / 7075.505 / 7124.366 (unchanged from #145/#146) | n/a | before==after | honest: single rung after holdout → `STRIPREFINE inserted=0`, `RELAX relaxed=0`; do not invent a lower rung |
| 6 | real fixture FULL chart (production-path smoke, pre-#148) | #147 | n/a (unbracketed fixture) | n/a | — | `strip_refine+relax` via #146 probe geometry: 127→487 nodes, 360 inserted, relax over them, 0 bracket violations, ~53 ms wall |
| 7 | v2 verification scene — #130 probes | #147 | point_lab v2 `--at 198 200`: corner v=130 `range=[0.00, 6.31]` (was `[-7.00, 6.31]`), ring 42→36, fit 5.44→3.76, geo estimate 4.39→**3.73** vs truth 3.85 (naive −0.13) | — | — | `worst_cell v2 5 5` runs (rc=0); its worst cells at the coast are land-side representation error, not the stencil leak. **No legacy test expects land-in-stencil**: full suite green after the barrier change |

Implementation notes:
- `src/interpolate/strip_relax.{h,cpp}`: provenance is a plain `originalNodeCount` (`StripRefineResult`
  carries it; `vertexOrigins()` expands it for diagnostics; `StripRelaxParams.originalNodeCount` pins
  `[0, count)`). Relaxation = synchronous double-buffered Jacobi over the barrier-guarded 1-ring
  (inverse-distance weights): `z = (1−α(v))·laplace + α(v)·z_prior`, α(v) decaying linearly from
  `alphaNear` (0.30 at d=0) to 1.0 at the sounding reach (0.65 × median contour link, calibrated on
  curvy: plateau 90–120 m), then clamped to the vertex's chart bracket. Originals (contours AND
  soundings AND walls) are pinned bit-exact. Determinism: fixed index order + **rings sorted by
  neighbour COORDINATE**, so the accumulation order (and the bitwise converged field) is invariant
  under vertex relabelling — proven by the permuted-input test (41/41 positions byte-identical).
- Measured ablations kept honest: a constant α=0.3 tether over the whole strip flattens the profile
  prior away and REGRESSES curvy (mean 53.2–54.1) — the distance-decaying tether is what makes #147
  work. An inverse-square weight law collapses the ring average onto the nearest contour corner
  (weakens the sounding pull, recon 45.599); plain 1/d is kept. An earlier accidental run tethered
  to the current iterate instead of the #146 prior (a pure smoother, converging to the harmonic
  field) measured recon 45.375 — slightly better on curvy, but it abandons the bracket-local prior
  anchor the ticket specifies; the tethered design is kept and still improves on #146.
- `kRingNodes` barrier (#130): `AnisoField.landNode` = depth<0 vertices, blocked alongside wall
  edges/wall nodes when `blockWalls=true` (`StencilFence`). At the relaxer's 1-ring scale land can
  never enter a water-side ring (stripRefine skips out-of-bracket land faces and the coast constraint
  separates sides) — the coast test asserts 0.0 leakage at relax level AND pins the fence where it
  actually operates: the 2-hop k-ring from the 10 m rung reaches the backshore unfenced (open=1,
  fenced=0 — non-vacuous fixture).
- Known caveat: at relax level `barrierLand` is a safety net (structural non-engagement, see above);
  the wall barrier DOES engage where wall nodes carry resolved depths. `emitExtremaSoundings`
  provenance guard lands in #148 (viewer wiring), which consumes `originalNodeCount`.
