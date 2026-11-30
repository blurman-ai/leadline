# 145 — Strip inspector (plan + cross/along sections) & hidden-isobath benchmark

- Stage: 4 (geomorphology / surface validation)
- Module: VALIDATE / TOOLS / GATES
- Complexity: medium — new `src/validate/strip_bench.{h,cpp}` + `tools/strip_lab.cpp` + `tools/plot_strip_lab.py` reusing `hormann_profile`, `contour_correspondence`, `contour_tin`, `iso_eye`, `sample`, plus a small multi-surface section fix in `tools/viewer/viewer.js`. Existing `v1`/`v2` baselines untouched.
- Depends on: —
- Blocks: 146, 147, 148
- Status: completed 2026-11-30 · **Start date:** 2026-11-30
- Gate artifacts: `gates/145_strip_curvy.png`, `gates/145_strip_curvy_after.png`,
  `gates/145_strip_real.png`, `gates/145_viewer_section.png`

> **Master context:** read [docs/STRIP_DENSIFY_PLAN.md](../../docs/STRIP_DENSIFY_PLAN.md) first for build
> commands, C++ style/lizard rules, and hard invariants vs executor freedom.
> Folded background references: [#124](../completed/124_real_chart_decimation_synthetic.md) (real-chart decimation),
> [#128](../completed/128_fixture_irregularities_curvy_isobaths.md) (curvy synthetic contours).

---

## 1. Goal

Before changing how vertices are inserted, build **one coherent eye and ruler** for densifying an isobath
inside a curved strip `(L1, L2)`:

1. **Hidden-isobath benchmark (`strip_bench`):** take either a **curved-slope synthetic scene** (with a
   headland bend, an embayment bend, and a few interior soundings — no channels or walls) OR a **real S-57
   chart** (`SparseChart`) with one intermediate contour level `L_mid` held out, reconstruct `L_mid` from
   the TIN (`contourLevel`), and measure **plan-view geometric deviation in metres** between the
   reconstructed `L_mid` and the held-out/truth `L_mid`.
2. **Strip Triptych inspector (`strip_lab` + `plot_strip_lab.py`):** around a chosen point `p` (defaulting
   automatically to the worst-deviation point in the bracketed strip, or `--at WX WY`), locate the
   bounding contour points `q1 ∈ L1` and `q2 ∈ L2` and emit a **3-panel vector view** in frozen axes:
   - **Panel 1 (Plan):** local window showing `L1`, `L2`, soundings, `TIN before` vs `TIN after` edges,
     reconstructed `L_mid` vs held-out `L_mid`, and both section lines.
   - **Panel 2 (Cross-strip vertical section):** along the working transect through `q1 -> p -> q2`
     (extended slightly into the bounding strips), plotting **actual `TIN before`**, **actual `TIN after`**
     (from real CDT insertion if an after-mesh is provided), and `truth` (when available).
   - **Panel 3 (Along-strip vertical section):** orthogonal to Panel 2 through `p`, checking longitudinal
     smoothness along the contour direction.
3. **Interactive viewer fix (`tools/viewer/viewer.js`):** update `updateSection()` so `Section L` slices
   **all visible surfaces** (color-matched per surface rather than `surfEntries.find(...)` slicing only the
   first one), and ensure `scripts/view.sh` or viewer controls make side-by-side `before`/`after` inspection
   straightforward.

---

## 2. Existing building blocks to reuse (do NOT duplicate)

- `src/chart.h`: `SparseChart`, `readChart`.
- `src/stage4.h`: `Stage4Mesh`, `buildMeshFromChart`, `buildMeshFromCdtInput`.
- `src/geomorph/contour_graph.h` & `src/geomorph/contour_correspondence.h`: `buildContourGraph`,
  `nearestPointOnLines` (already computes exact nearest point on a `ContourLine` set).
- `src/interpolate/hormann_profile.h`: `buildLevelLines`, `hormannAt` (locates `q1 ∈ L1`, `q2 ∈ L2`).
- `src/contour_tin.h` & `src/validate/iso_eye.h`: `contourLevel(tin, L)`, `toSegments`, `isoStats`.
- `src/interpolate/sample.h`: `sampleDepth(tin, dcel, gridPt, hint)` for true piecewise-linear TIN sections.
- `src/validate/surface_diag.h`: `surfaceDiagnostics` / `edgeDihedral` for truth-free wrinkle numbers.

> **Important:** keep the new curved-slope synthetic scene in `strip_bench` (or a new scene name in
> `lab_scene`) — **do NOT modify existing `v1` or `v2` scenes**, as 368 existing tests pin their baselines.

---

## 3. What to implement (with engineering room on details)

1. **Curved-slope test scene (`curvy`):**
   - Build a clean deterministic analytic depth field + `SparseChart` (e.g., 1000×1000 m domain, monotone
     base slope modulated by 2–3 smooth Gaussian/sinusoidal ridges & embayments so source contours `{5, 15}`
     and held-out truth contour `10` bend noticeably, plus a handful of interior soundings).
2. **Contour hold-out & plan-view line metric (`src/validate/strip_bench.{h,cpp}`):**
   - Given a `SparseChart` and a target `holdoutLevel` (e.g. `10.0` m, or auto-picked middle rung from
     `chartLevelsUnique`), remove `holdoutLevel` from the input chart while keeping it aside as the
     reference `ContourLine` set.
   - Rebuild the TIN on the thinned chart, extract `contourLevel(tin, holdoutLevel)`, and measure plan-view
     distance (in world metres, using `Quantizer::toWorldX/toWorldY`) between reconstructed segments and
     reference segments.
   - **Population rule (mandatory):** real S-57 contours are often open arcs near chart borders. Split
     samples into **bracketed-strip** (where both `L1` and `L2` exist within reasonable local reach) vs
     **unbounded/border** samples, and print counts and stats (`mean`, `p95`, `max`, `worst@(wx, wy)`) for
     the bracketed population separately from unbounded ones.
   - Also support an **oracle single-point check** (`--oracle-at WX WY` or `--insert WX WY Z` on synthetic
     `curvy`) so an agent can test inserting `z = truth` vs `z = P1` at one point and immediately see
     whether `after` moves on Panel 2 & Panel 3.
3. **CLI + Triptych plotter (`tools/strip_lab.cpp` + `tools/plot_strip_lab.py`):**
   - C++ outputs deterministic summary lines to `stderr`/`stdout` (numbers only — no `PASS`/`FAIL` words)
     and structured plot data for the 3 panels; `plot_strip_lab.py` only reads and draws (~80–120 lines,
     frozen y-scale across `before`/`after`/`truth`).
4. **Viewer section improvement (`tools/viewer/viewer.js`):**
   - Replace single-surface `surfEntries.find` in `updateSection()` with per-visible-surface slicing (using
     each surface's tint color when set), and add a quick lateral view button (looking along the horizontal
     plane / contour direction toward `controls.target`) so vertical height differences are readable without
     manual camera wrestling.

---

## 4. Verification (`Промер`) & Definition of Done

- **Unit / invariant tests (`tests/strip_bench_test.cpp`, registered in `CMakeLists.txt`):**
  1. Zero-offset sanity: comparing a contour set against itself yields `0.0` m deviation; a known parallel
     shift of `Δ` m yields `≈ Δ` m deviation.
  2. Hold-out integrity: holding out `L_mid` removes all `L_mid` segments from the thinned chart while
     leaving retained levels and soundings untouched.
  3. Determinism: two identical runs produce byte-identical numeric output.
- **Real & synthetic baseline run (record numbers in §5 below):**
  - Run `strip_lab curvy` and `strip_lab --chart <real_chart>` (use `tests/fixtures/real/enc_us5ny1cm_sub.chart`
    and, if `data/enc/` is present locally, e.g. `data/enc/US409860.chart`).
  - Render the triptych PNG into `gates/` (gitignored) and verify visually that on the curved bend Naive P1
    visibly chord-sags away from the held-out contour and that Panel 2 cuts cleanly across `L1 -> p -> L2`.
- **Quality gates:** full `( cd build/debug && ctest --output-on-failure )` green; `scripts/lint.sh` clean
  on all new/modified C++ files (`NLOC <= 30`, `CCN <= 15`, `args <= 5`).

---

## 5. Session log (executor fills)

| # | run / check | command | key numbers (n, mean/p95/max offset m, worst@(x,y), isoStats) | notes |
|---|---|---|---|---|
| 1 | unit tests + ctest | `( cd build && ./leadline_tests )`; `( cd build && ctest --output-on-failure )` | 377 tests, 0 failed, 0 check failures; ctest 2/2 passed in 83.87 s (`leadline_tests`, `gallery_profile_parity`) | strip cases: `deviation_stats_known_geometry`, `deviation_stats_per_axis_quantizer`, `holdout_removes_only_the_hidden_rung`, `curvy_reconstructs_and_is_deterministic`, `real_chart_runs_unbracketed` |
| 2 | scoped lint | `scripts/lint.sh src/validate/strip_bench.cpp src/validate/strip_bench.h tests/strip_bench_test.cpp tools/strip_lab.cpp` | format OK · cppcheck OK · lizard OK (CCN≤15, nloc≤30, args≤5) | PATH must put `/usr/bin` before a broken `~/.local/bin/clang-format` wrapper |
| 3 | curvy baseline (no insertion) | `./build/strip_lab curvy` | holdout 10, L1/L2 = 5/15, reach 1086.09 m, window 1200 m. recon bracket n=117 mean 46.71 p95 100.83 max 102.65 worst@(271.9444, 427.2453); ref bracket n=129 mean 54.19 p95 102.28 max 102.65 worst@(296.25, 327.5097); both unbracketed n=0 | closed synthetic ladder: every sample is inside L1/L2 by construction |
| 4 | curvy oracle insertion | `./build/strip_lab curvy --oracle-at 271.9444 427.2453` | CROSS `max abs(TIN − truth)` 1.975 m → 0.969 m; 156 `TINA` edges; `META after=1` | insert at hidden-rung worst point with `z=truth`; t=0 goes 10.000 → 11.582 = truth |
| 5 | real fixture | `./build/strip_lab --chart tests/fixtures/real/enc_us5ny1cm_sub.chart` | holdout 18.2, L1/L2 = 0/0 (`have_strip=0`), recon unbounded n=277 mean 6410.73 p95 7075.51 max 7124.37 worst@(2963.75,1959.67); ref unbounded n=148 mean 5915.40 p95 5999.94 max 6003.45 | fixture has only two levels (3.6, 18.2); `autoHoldoutLevel` picks the deeper one, so no lower neighbour and no honest bracket. the bench reconstructs only 6 LREC segments (1 midpoint falls in the 400 m plot window) — the 18.2 rung is at the mesh depth maximum and is not recovered |
| 6 | viewer headless gate | `node --check tools/viewer/viewer.js` + `viewer-export tools/viewer` + Chrome headless screenshot | rc=0; `gates/145_viewer_section.png`; status line reads `4 visible surface(s) sliced at this L`; Side/Top view buttons render | `Section L` now slices every visible surface in its own colour; no JS console errors in the screenshot run |
| 7 | anisotropic metric | new test `strip_bench_deviation_stats_per_axis_quantizer` | 12 grid units at `scaleY=4` → 3.0 m; sampling 10 world metres at 5 m step → n=3 | guards the #133/#135 per-axis Quantizer contract (grid unit ≠ metre) |
| 8 | triptych render | `/tmp/plotenv/bin/python tools/plot_strip_lab.py gates/145_strip_curvy_after.png < curvy_after.out` | 8 recon segments, 201 CROSS samples; real fixture 1 recon segment, 136 CROSS samples; PNG written | `gates/145_strip_curvy.png` (before only), `gates/145_strip_curvy_after.png` (oracle insertion), `gates/145_strip_real.png` (unbracketed fixture). Their y-axes are shared per section panel (before/after/truth) |

Implementation notes:
- `src/validate/strip_bench.cpp` works entirely in world metres after `Quantizer::toWorldX/Y`; bracket classification, width, reach and `deviationStats` no longer compare grid lengths. The ladder is kept as exact `WorldSeg` endpoints (`worldLadder`), not re-rounded to the integer grid.
- `runStripBenchmark` is split into small helpers (`prepareHoldout`, `sampleSides`, `fillNoStrip`, `bracketPopulation`, `pickReach`, `fillStrip`, `pickWorst`) so each stays under the lizard budget.
- Auto bracket reach is `2 × median bracketed width` (override: `StripBenchOptions::bracketReachM`); `-1` means no width filter.
- A no-strip chart reports `l1 = l2 = 0`, never a half ladder; all samples are in the unbracketed population. On the two-level fixture this is the honest result, not a missing run.
- `tools/strip_lab.cpp` converts the probe to grid before `nearestOnLevel`, then converts `Q1/Q2` back to world with `originX/Y + grid/scaleX/Y`; the earlier grid/world mix was a latent unit bug.
- `tools/plot_strip_lab.py` parses the 6-token `PLAN SND` row and draws `TIN before` (gray) / `TIN after` (blue), held-out truth (green dashes), reconstruction (red), section cuts (dotted) and probe (`+`).
- `tools/viewer/viewer.js` slices every visible surface into its own coloured `LineSegments` (`sectionGroup`), reports how many surfaces were sliced, and adds Side/Top view buttons.
