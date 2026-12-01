# 146 — Strip-aware TIN densification on curved slopes (flat-ear skeleton + profile depth)

- Stage: 4 (geomorphology / interpolation)
- Module: INTERPOLATE / GEOMORPH
- Complexity: medium-hard — new `src/interpolate/strip_refine.{h,cpp}` + `tests/strip_refine_test.cpp`, integrating `skeleton.h`, `hormann_profile.h`, and `cdt.h` while keeping exact integer predicates, `movedSourceVertices == 0`, and `bracketViolations == 0`.
- Depends on: 145
- Blocks: 147, 148
- Status: completed 2026-11-30 (GLM strip-track run; uncommitted — author review pending)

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

Filled 2026-11-30 by the GLM strip-track run. Baselines from #145 (re-run at handoff HEAD):
curvy recon bracketed `n=117` mean 46.7126 / p95 100.8252 / max 102.6540 m, ref bracketed `n=129`
mean 54.1947 m; real fixture honestly unbracketed (`have_strip=0`, recon unbounded `n=277`
mean 6410.728 m). Unit trap honored: `hormannAt`/`ContourLine` stay in grid coordinates; only
thresholds and printed widths convert via per-axis `Quantizer` scales.

| # | scene / chart | variant (naive / lin / c1) | inserted pts | bracketed offset mean / p95 / max (m) | isoStats (comp / turnDeg) | notes |
|---|---|---|---|---|---|---|
| 1 | curvy (holdout 10, L1/L2=5/15) | naive P1 | 0 | 46.7126 / 100.8252 / 102.6540 (recon, n=117); ref 54.1947 (n=129) | 1 comp / 11.4524 deg, tiny=0 | #145 baseline, default `strip_lab` output byte-identical after the change (re-verified) |
| 2 | curvy | lin, defaults (span=0.25·link=38.3 m, spacing=min(0.15·width, 0.4·link)=61 m, 2 passes) | 42 | **45.5793 / 97.4731 / 98.8263** (n=131); ref 50.9778 (n=129, was 54.19) | 1 comp / **3.9879** deg, tiny=0 | mean/p95/max all improve directionally; isobath 3x smoother; bracketViolations=0 |
| 3 | curvy | c1 (`--strip-c1`), same span, spacing 50 | 51 | 46.4969 / 99.4657 / 101.5662 | 1 comp / 3.5136 deg | c1 (eq.4/5, one-sided on the 2-rung thinned ladder) is ~0.9 m-mean WORSE than lin at matched density → lin kept as default, as the ticket anticipated for open ends |
| 4 | curvy | lin, denser sweeps (`--strip-span 20 --strip-spacing 20`) | 92 | 44.5020 / 97.4731 / 98.8263 | 1 comp / 3.9231 deg | diminishing returns past ~40 pts; defaults stay at the calibrated 38/61 m |
| 5 | curvy cross-sections vs truth (numeric polarity check) | lin defaults | 42 | CROSS at bank bump `--at 280 330`: rms 1.1133→1.0794, max 2.0159→1.9873; CROSS at embayment `--at 720 650`: rms 0.9118→**0.7819**, max 1.7952→**1.6046** | — | inserted points bend the surface the CORRECT way on both the convex bank and the concave embayment — no sign flip on either bend |
| 6 | real fixture `enc_us5ny1cm_sub.chart` (bench path, holdout 18.2) | lin defaults | 0 | unbracketed n=277: 6410.728 / 7075.505 / 7124.366 (unchanged) | before=after: 1 comp / 65.8489 deg | honest: holding out one of the two rungs leaves a single-level chart, no strip exists → `inserted=0`. Do not invent a lower rung (#145). |
| 7 | real fixture, FULL chart (no holdout; production-path smoke, pre-#148 wiring) | lin defaults | 360 | n/a (unbracketed fixture; bench populations do not apply) | iso@18.2: 2 comp / 21.4355 → 3 comp / 22.0933 deg, len 3085.5→3379.6 m | `nodes 127→487, faces 239→952, flat 135→92, bracketViolations=0, 12 ms wall`. Smoke/perf only — not bracketed proof. Component count +1 at the unbracketed deep rung (no tiny islands, tiny=0); flagged for the author's eyeball. |
| 8 | v2 verification scene (read-only) | lin defaults | 944 | n/a | — | `flat 12→2`, bracketViolations=0 — the flat-ear mechanism (polarity from free-edge neighbours) works on a real scene; curvy itself has NO flat faces (its soundings split every same-rung face), so the flat-count decrease is asserted on v2 |

Implementation notes:
- `src/interpolate/strip_refine.{h,cpp}`: per pass, faces are classified (flat ear = all three corner
  depths at one exact rung; spanning strip face = ALL corner depths, soundings included, inside one
  adjacent rung pair; anything reaching past both rungs is outside the bracket and untouched). Flat
  pockets get polarity from the depths across their FREE edges (mixed evidence or a missing neighbour
  rung → skip: closed single-rung pockets stay untouched). Candidates are integer face centroids
  (`faceCentroid`), required `strictlyInsideFace` (reused from refine.h), deduped by exact node key
  and by a map-keyed world-metre bucket grid; z from `hormannAt().lin` (`.c1` behind `useC1`) clamped
  strictly inside `(L1+eps, L2-eps)`. Rebuild via `delaunayConstrained` + `buildTinField` per pass;
  inserted nodes are appended to `CdtInput::nodes/depth/wallNode=false`, constraints never touched.
- Thresholds derive from the chart's own scale: span limit `0.25 × median contour link`, spacing
  `min(0.15 × local strip width, 0.4 × median link)` — calibrated on curvy (median link 153 m →
  span 38 m / spacing 61 m), sane on the fixture (median link 5.5 m). First attempt (3×link,
  0.25×width) inserted only 1 point on curvy and made the bench worse (mean 49.40) — the coarse
  curvy chart (56 nodes, 40 soundings) drove the recalibration; every intermediate measurement is in
  rows 1–4 above.
- New diagnostics (keepable): `strip_lab --strip-refine [--strip-c1 --strip-span M --strip-spacing M
  --strip-passes N]` emits `STRIPREFINE` (counts), `ISO variant=before/after` (isoStats of the
  reconstructed holdout), and `PLAN STEINER x y z` rows; the bench gained `StripDensify::StripRefine`
  + `stripStats`/`steinerNodes`/`steinerDepth` so tests and the tool share one measurement path.
  Default `strip_lab` output verified byte-identical to the #145 baseline for curvy and the fixture.
- Honesty notes: (1) the triptychs `gates/146_strip_curvy_naive.png`,
  `gates/146_strip_curvy_refined.png`, `gates/146_strip_real_refined.png` were rendered but the
  executor could not visually inspect images in this environment — row 5's numeric cross-section
  comparison at both bends is the polarity evidence; the author should still eyeball the PNGs.
  (2) Prior-z is 0.7–1.5 m shallow vs truth near the curvy bank bump (distance-ratio undershoots
  interior bumps) — the residual after #146 is exactly the sounding reconciliation #147 owns.
