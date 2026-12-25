# PIPELINE.md — how leadline is built and what exactly is checked (as-built vs BRIEF)

_Snapshot "how it really is now", 2026-06-24._ Source of truth for what's done — `git` +
[TIMELOG.md](../TIMELOG.md); for scope — [BRIEF.md](../BRIEF.md) §6 and [ROADMAP.md](ROADMAP.md);
Stage 4 methods — [GEOMORPHOLOGY_METHODS.md](GEOMORPHOLOGY_METHODS.md). This doc describes **what
happens in code** and **how it differs from BRIEF**. Where doc and BRIEF diverge — BRIEF
is more authoritative on intent, this doc more honest on fact.

---

## 0. Idea and invariant philosophy

leadline takes **sparse vector chart** (contours + soundings + DEPARE + walls) and builds
advisory-reconstruction between charted-contours, **never contradicting source**. Surface is
**TIN only** (irregular constrained Delaunay triangulation); no raster grid in pipeline
(dense DTM is held-out truth for validation only).

Main Stage 4 pivot: old thesis "geomorph must beat P1 on RMSE" dropped. P1 on constrained
Delaunay TIN proved strong baseline, and many smoothing/approximating operators degraded
held-out RMSE. Product v1 now formulated as **chart-preserving advisory layer**:
C1/display surface + confidence + morphology/probe layers + honest per-region validation.

So code and documentation have two different paths:
- **Product path:** sparse chart → CDT/DCEL/walls → P1 baseline → C1/display surface (currently
  Clough-Tocher with tension) → confidence → viewer/probe/VTK export → validation.
- **Experiment path:** MLS/TangentBlend, DDT, sliver/off-center refinement, skeleton/thalweg, Hormann,
  error-driven placement, feature-labeling. These modules don't become product default without separate
  decision, testing, and visual gate.

Two rules holding the whole project (CLAUDE.md, BRIEF §6/§7):
- **"Not visible — not done":** stage exists only with gate image in `gates/`.
- **"Not tested — not done":** stage exists only with invariant test.

Geometry is **exact**: predicates `orient2d`/`inCircle` in `__int128`, no float-epsilons. New
vertices placed strictly inside face / on constrained edge → no constructed intersection points,
no snap needed.

---

## 1. End-to-end data flow

```
                          ┌─ held-out truth DTM (validation only, NOT input) ─┐
                          ▼                                                     ▼
 seabed/truth_field ─► contour_extract + sounding_sample ─► chart (SparseChart) validate/
   (analytic OR          (marching squares,                  = PIPELINE INPUT    error_metrics
    real DTM)            sparse sample)                           │            (RMSE by region)
                                                                   ▼                  ▲
                                          cdt_input ─► cdt (constrained Delaunay) ─► dcel
                                          (node dedup,    (Bowyer–Watson + Anglada)  (half-edge,
                                           wall-flags)            │                   wall-barrier)
                                                                  ▼                        │
                                                            tin_field (P1 depth) ────────┤
                                                                  │                        ▼
                                  interpolate/sample (P1 baryDepth) ─► contour_tin ─► .iso (Stage 3)
                                                                  │   (face-marching)
                                                                  ▼
                          geomorph/{slope,confidence,features} + interpolate/{clough_tocher,aniso,...}
                                              (Stage 4 product+experiments, see §6)
```

Correspondence to BRIEF §5 modules: `ingest` split into 5 files here (seabed/truth_field/
contour_extract/sounding_sample/chart); `walls` not separate module — wall-semantics lives in
`cdt_input` (flag) + `dcel` (adjacency barrier); `routing` not yet exists. Details — §6.

---

## 2. Stage 0 — foundation (READY)

**What it does.** Integer geometry and exact predicates — technical foundation of everything.

| Module | What |
|---|---|
| `point.h` | `Point{int64_t x,y}` on integer grid; exact equality |
| `grid.h` | `kGridMax = 2^29` — boundary at which orient2d/inCircle determinants fit in `__int128` |
| `predicates.{h,cpp}` | `orient2d(a,b,c)`, `inCircle(a,b,c,d)` — exact sign in `__int128`, `sign128` |
| `quantizer.{h,cpp}` | world ↔ grid (`toGrid`/`toWorldX/Y`), fixed scale+origin |
| `seabed.{h,cpp}` | `seabedDepth(x,y)` — analytic seabed (slope + channel + bank + wall), truth only |
| `truth_field.{h,cpp}` | `TruthField` (dense depth grid) + `sampleSeabed`, text I/O — truth only |

**What's tested.** `predicates_test`: orient2d gives correct sign where `double` rounds to 0;
`inCircle` exact on co-circular and at scale ~2^29 (distinguishes inside/on/outside at ±1).
`geometry_test`: round-trip world→grid→world lossless. `seabed_test`: channel deeper than flanks,
bank shallower, wall — discontinuity > 0.5·step; determinism.

**vs BRIEF.** §2 (exact predicates) — fulfilled and beyond: own `__int128` instead of Shewchuk
`predicates.c`. §1 (truth for validation only) — honored.

---

## 3. Stage 1 — ingest / sparse-source (CLOSED: M1 analytic + M2 real data)

**What it does.** From dense truth builds **sparse input** on integer grid.

| Module | What |
|---|---|
| `contour_extract.{h,cpp}` | marching squares over truth field → `Contour{level, segments}`; vertices quantized, immutable; saddles (cases 5/10) fixed |
| `sounding_sample.{h,cpp}` | sparse sample `Sounding{pos,depth}` every `step` nodes |
| `chart.{h,cpp}` | assemble `SparseChart{contours, soundings, depare, walls}` (= **pipeline input**) + text read/write |

**CLI.** `stage1 <outdir>` (analytic → truth.grid + sparse.chart, levels {10,15,20}, DEPARE
10–20, wall); `stage1-grid <in.grid> <out.chart>` (real DTM, levels/DEPARE from depth range);
`gen-seabed <out.grid>`. Real ingest — Python at boundary: `tools/ingest_dtm.py` (EMODnet,
rasterio), `tools/ingest_s57.py` (NOAA ENC S-57, pyogrio+shapely).

**Gates.** `gates/stage1_sparse_over_truth.png` (M1), `gates/stage1_real_sparse_over_truth.png` +
`gates/real_enc_chart_us5ny1cm.png` (M2).

**What's tested.** `chart_test`: round-trip preserves levels/endpoints/positions/depths with zero
deviation; all vertices within grid. `contour_test`: ramp isobath z=x at level L is vertical
x=L; level outside range empty. `sounding_test`: sub-grid counter correct, depth = truth,
determinism. `real_ingest_test`: real EMODnet and real ENC pass same pipeline and
round-trip exactly.

**vs BRIEF.** §6 Stage 1 — fully implemented (one chart, no intersections). §4 "sparse-source
trick" (dense DTM → coarse contours + soundings, truth set aside) — implemented.

---

## 4. Stage 2 — CDT + walls + DCEL (CLOSED, gate accepted)

**What it does.** Builds **depth-bearing TIN**: contours/coastlines/walls become mesh edges,
originals immutable, adjacency across wall broken.

| Module | What |
|---|---|
| `cdt.{h,cpp}` | `delaunay` (Bowyer–Watson, super-triangle + removal); `delaunayConstrained` (Anglada: insert constraint by pseudo-polygon re-triangulation; split on collinear; **intersecting constraints rejected**, not snapped); `LiveCdt` live insertion for the canonical scheduler — engine inventory in [CDT_ENGINES](CDT_ENGINES.md) |
| `cdt_input.{h,cpp}` | `cdtInputFromChart` — nodes (dedup by exact coordinate), per-node depth, wall-flags, constraints; typed wall depth resolved here (coastline 0, quay negative dry-side height) |
| `dcel.{h,cpp}` | `buildDcel` (half-edge: twin/next/face); `neighborFace` = −1 across wall/boundary — **barrier** |
| `tin_field.{h,cpp}` | `TinField{ct, depth}` + `faceDepths(face)` — depth-bearing surface |

**CLI.** `cdt <chart> <out.tin>` (CDT + `.tin` v2 for viewing constrained mesh);
`triangulate <chart> <out.tin>` (unconstrained Delaunay). Typed wall depth is fixed during input
assembly, so product depth-surface commands do not perform a separate caller-side resolution step;
two-sided wall substitution remains a stage4/viewer sampling overlay (`geomorph/wall_zdouble`), not
the triangulation itself. Raw `cdt`/`triangulate` exports are mesh diagnostics, not registry surface artifacts.

**Gates.** `gates/stage2_cdt_analytic.png`, `gates/stage2_cdt_enc_us5ny1cm.png`.

**What's tested.** `cdt_test`: Delaunay CCW + inCircle property (incl. 4×4 co-circular stress);
existing-constraint edge marked without rebuild; intersecting inserted by Anglada;
**intersecting constraints throw exception**; index determinism. `dcel_test`:
twin(twin)==he, next=3 cycle, Euler V−E+F=2, **wall blocks neighborFace**. `stage2_invariants_test`:
on real ENC — all constraints present as edges, originals exact, **no edge crosses wall**. `cdt_input_test`:
dedup shared vertex, wall-flags, depth transfer.

**vs BRIEF.** §6 Stage 2 — implemented. Design deviation: own CDT (Anglada) instead of Triangle;
walls not as "duplicated vertices at two z", but as **constrained-edges with adjacency barrier** +
honest one-sided node depth (two-sided z-jump deferred to Stage 4 — see §8).

---

## 5. Stage 3 — naive interpolation + contouring (CLOSED, gate accepted)

**What it does.** Intentionally **naive** baseline: P1-linear surface on faces + dense isobaths;
angularity/terraces intentional (Stage 4 motivation).

| Module | What |
|---|---|
| `interpolate/sample.{h,cpp}` | `locateFace` (visibility-walk by orient2d, fallback to brute-force); `baryDepth` (P1 barycentric, exact areas `det2` in `__int128`, originals-exact); `sampleDepth` (nullopt outside hull) |
| `contour_tin.{h,cpp}` | `contourLevel` — face-marching: level crosses exactly 2 edges on face → one `IsoSeg{double}`; tie-rule `z≥L="above"`; walls — barriers |

**CLI.** `densify <chart> <out.iso> [interval]` — chart → CDT → resolve depths → TinField → dense
isobaths strictly between source-levels (default 1 m), and below the deepest one down to the deepest sounding (#266).

**Gate.** `gates/stage3_naive_isobaths.png` (before/after/truth + zoom).

**What's tested.** `stage3_bracket_test`: **every** densified segment of level L lies on face
whose corner depths bracket L (zero violations); originals exact; determinism. `sample_test`:
barycentric by hand values; locate inside/outside; determinism. `contour_tin_test`: single-triangle
by hand (straddle-edge midpoints); level outside range empty; vertex exactly on level —
correct/null segments. `tin_field_test`: depth aligned with vertices, `faceDepths` in order a,b,c.
`wall_depth_test`: resolve kills 0-spike at wall, non-wall nodes untouched, determinism.

**vs BRIEF.** §6 Stage 3 — implemented with deliberate narrowing: **P1 only** (Coons and refinement
vertex insertion deferred — smoothing would hide terraces that gate must show; task 040).
Degenerate wall-face: contouring respects wall as barrier (separate "contour along break-line"
branch not yet — see §8).

---

## 6. Stage 4 — advisory surface + morphology (IN PROGRESS)

**What's built and tested.**

| Module | What |
|---|---|
| `geomorph/slope.{h,cpp}` | `faceSlope` — per-face gradient (dz/dx,dz/dy), inclination, aspect (−1 if flat) |
| `geomorph/anisotropy.{h,cpp}` | per-vertex structure tensor S=Σ A·g·gᵀ over one-ring; `solve2x2` → `DirectionField{theta, coherence}` |
| `geomorph/confidence.{h,cpp}` | `confidenceAt` = exp(−(d/dRef)²), d = min distance to face corners; C=1 at node, →0 in gaps |
| `interpolate/clough_tocher.{h,cpp}` | product/display C1 surface: vertex-gradient Clough-Tocher with tension vs ringing; originals-pin via vertex interpolation |
| `interpolate/aniso_estimator.{h,cpp}` | common facade for `anisoEstimateAt`: MLS/TangentBlend/CloughTocher methods, k-ring wall barrier, hard-pin originals |
| `validate/error_metrics.{h,cpp}` | `regionReports` — sample truth, P1 vs geomorph, RMSE/meanAbs/maxAbs by region (Channel/Bank/Slope/Wall) + reduction% |
| `debug/probe.*`, `export/probe_json.*`, `export/viewer_*` | visual gate/debug channel: layers, landmarks, inserted points, viewer/probe export |

**CLI.** `stage4 <outdir>` — builds analytic Stage 4 mesh, samples truth/naive/advisory/confidence
and writes `metrics.txt`. `viewer-export`/`viewer-export-chart` — main visual gate path;
`vtk-export` — ParaView bundle.

**Gates.** `gates/stage4_honest_geomorph_vs_naive.png` — honest negative of old RMSE-headline.
New Stage 4 gate candidates live in viewer/probe and separate experimental images
(`confidence_analytic.png`, `084_ddt_*`, `skeleton_083a.png`, wall/profile/headline gates).

**Main finding (honestly).** Geomorph operators did NOT get stable RMSE-win over P1: MLS/
steered-mean/TangentBlend/some C1-approaches often degraded held-out error. This changes story:
product path value — not "magically more accurate than P1", but **advisory chart-preserving reconstruction** with
visible confidence, C1/display-smoothness and morphological hints. Any new interpolant
(Hormann, placement, DDT+thalweg) goes as experiment with kill-criterion.

**What's tested.** `slope_test` (east→aspect 90, north→0, flat→−1, determinism);
`anisotropy_test` (solve2x2 on known, linear field coherence=1, determinism);
`confidence_test` (=1 at node, monotone decline, ∈[0,1], determinism); `aniso_estimator_test`
(**originals-exact**, within chart range and changes surface, determinism); `error_metrics_test`
(final per-region stats, determinism; correct region classification).

**vs BRIEF.** §6 Stage 4 — **partial and with pivot.** Built: slope/aspect, structure tensor,
confidence, C1/display surface, wall z-double, flow/curvature/bank/thalweg/carve/DDT/sliver/skeleton
experiments and probe/export infrastructure. Not closed as product: 094 wall-aware source contours,
085 visual probe gate, 083 skeleton+soundings thalweg, routing demo and final validation/story.
Main divergence: BRIEF §7 expected positive naive-vs-geomorph delta; actually delta is not reliable
value proposition, so product value redefined as advisory morphology + confidence + chart preservation.

---

## 7. Stages 5–6 — NOT started

- **Stage 5 (routing-demo).** Product routing not yet started. Plan (backlog 034–037): passability
  `synthetic_depth − draft − UKC` with confidence transfer; three modes (raw / naive /
  advisory/confidence) on one DEPARE 10–20 area, draft 12.5; opt. AIS-overlay; gate —
  three-mode panel with visible uncertainty.
- **Stage 6 (validation + article assets).** Partial `validate/error_metrics` (RMSE by region) exists.
  Plan (038–039): complete per-region table + headline error-reduction + export gates/metrics/TIMELOG.

---

## 8. What exactly is tested — by BRIEF §7 invariant families

231 test cases in direct `leadline_tests` (own harness, `LL_TEST`), green as of 2026-06-24.
Canonical heavy run — `scripts/check.sh` (lint + pre-push build/ctest). Breakdown by §7:

| Invariant (§7) | What it means | Where tested |
|---|---|---|
| **Consistency** (hard) | every original sounding/contour vertex reproduced exactly (zero deviation) | `chart_roundtrip…`, `stage2_enc_constraints…`, `stage3_originals_exact`, `aniso_originals_exact`, `real_ingest` (both), `sample_barycentric` (at vertices), `wall_depth` (non-wall), `cdt_input_carries_node_depth` |
| **Bracket** | synthetic isobath between two source-contours stays numerically between them (zero violations) | `stage3_bracket_no_violations`, `contour_tin_test` (single-triangle, vertex-on-level), `chart_test` (DEPARE-range) |
| **Predicate exactness** | near-collinear / large-scale where `double` lies about sign, exact predicate gives correct | `predicates_test` (orient2d/inCircle, scale 2^29), `cdt_test` (inCircle on co-circular), `anisotropy_solve2x2` |
| **Naive-vs-advisory delta** | honest P1 comparison, but NOT main value proposition | `error_metrics_test`, `headline_*`, Stage 4 metrics. Negative/mixed results recorded as kill-criteria, not hidden |
| **Wall-no-leak** | adjacency/traversal/contouring don't cross wall | `dcel_wall_blocks_adjacency`, `stage2_wall_no_leak…` |
| **Determinism** (project goal) | same input → byte-identical output | CDT, sample, slope, anisotropy, confidence, surface methods, DDT/sliver/skeleton/probe/viewer exports, etc. |
| **Fidelity** (RMSE/mean-abs/max by region) | synthetic vs held-out truth | `validate/error_metrics` + `error_metrics_test` |
| **Visual gates** | images/viewer themselves = acceptance criterion | `gates/` + probe/viewer (`085`); new feature tasks must show their layer via probe |

---

## 9. Summary "BRIEF §6 → fact"

| Stage (BRIEF §6) | Plan | Fact | Delta |
|---|---|---|---|
| 0 foundation | exact predicates + grid | ✅ own `__int128`, kGridMax 2^29 | beyond: own instead of Shewchuk.c |
| 1 ingest | sparse-source, one chart | ✅ M1 (analytic) + M2 (EMODnet+ENC) | complete |
| 2 CDT+walls+DCEL | CDT, break-edges, barrier | ✅ Anglada CDT, DCEL wall-barrier | own CDT; wall = constrained+barrier, not z-duplicate |
| 3 interpolation+contouring | linear/Coons, dense isobaths | ✅ P1 + face-marching | Coons/refinement deferred (040); no wall-along-breakline branch |
| 4 advisory surface + morphology | slope/flow/curv/thalweg/aniso/confidence/DEPARE-gap | ⚠ product path: C1/display+confidence+probe; experiments: flow/curv/thalweg/DDT/sliver/skeleton | pivot: value = advisory morphology/confidence, not guaranteed RMSE-win; 094/085/083 still product blockers |
| 5 routing-demo | three modes + confidence | ❌ not started | backlog 034–037 |
| 6 validation+article | RMSE + assets | ⚠ partial (`error_metrics`) | backlog 038–039 |

---

## 10. Conscious deviations from BRIEF (recorded in DECISIONS)

- **Own CDT (Bowyer–Watson + Anglada)** instead of Triangle — minimal dependencies, DCEL ours anyway.
- **Own test-harness** instead of Catch2 — offline, zero dependency, g++ 8.3 toolchain.
- **`ingest` split into 5 files** (seabed/truth_field/contour_extract/sounding_sample/chart) and
  **no separate `walls`** (wall-semantics in cdt_input+dcel) — otherwise follow BRIEF §5 layout.
- **Wall = constrained-edge + adjacency barrier** (not "duplicated vertices at two z");
  two-sided z-jump deferred.
- **Stage 4: pivot product story** — geomorph not obliged to beat P1 on RMSE; v1 value =
  chart-preserving advisory surface + confidence + morphology/probe. Negative RMSE-results
  stay part of validation, not headline.
- **Product/experiment split:** Clough-Tocher display/confidence/viewer — product path v1; MLS/DDT/
  sliver/skeleton/Hormann/placement — experiment path until separate decision.

---

## 11. How to run

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
( cd build/debug && ctest --output-on-failure )     # invariants
./build/debug/leadline stage1 out/                  # analytic: truth.grid + sparse.chart
./build/debug/leadline cdt out/sparse.chart out/a.tin
./build/debug/leadline densify out/sparse.chart out/a.iso 1.0
./build/debug/leadline stage4 out/                  # advisory fields + metrics.txt
./build/debug/leadline viewer-export out/           # probe/viewer gate bundle
```
Gate rendering — Python/C++ tools in `tools/` (graphics/diagnostics only); interactive gate —
viewer/probe from 085.
