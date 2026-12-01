# 148 — Wire strip densification into `leadline densify` CLI and `/view` gate

- Stage: 4 (product integration & visual gate)
- Module: CONTOUR / EXPORT / TOOLS
- Complexity: medium — wires `#146`+`#147` (`strip_refine` + `strip_relax`) into `src/main.cpp` (`cmdDensify`, `cmdViewerExport`, `cmdViewerExportChart`) and `src/export/viewer_data.cpp` (`emitExtremaSoundings` provenance guard + toggleable strip-densified TIN surface), plus end-to-end invariant tests.
- Depends on: 145, 146, 147
- Blocks: —
- Status: completed 2026-11-30 (GLM strip-track run; uncommitted — author review pending)

> **Master context:** read [docs/STRIP_DENSIFY_PLAN.md](../../docs/STRIP_DENSIFY_PLAN.md) and
> [docs/VIEWER.md](../../docs/VIEWER.md) before touching `main.cpp` or `viewer_data.cpp`.

---

## 1. Goal

Close the long-standing lab-to-product gap (`063/085`, where inserted Steiner points went into a throwaway
`CdtInput` and `densify` sliced the raw Stage-3 P1 mesh):

1. **`leadline densify` integration (`src/main.cpp` / `src/densify.{h,cpp}`):**
   - Add strip-based TIN densification + relaxation (`#146` + `#147`) to the `densify` pipeline so exported
     `.iso` contours come from the geomorphologically densified TIN, while preserving `--naive` (or
     equivalent flag) so Stage-3 naive P1 remains reproducible for A/B comparison and existing Stage-3
     regression tests stay untouched.
2. **3D `/view` integration (`src/main.cpp` + `src/export/viewer_data.cpp`):**
   - Emit the actual **strip-densified TIN** (`surface/strip-tin`, true vertex count `N_orig + N_ins`, NOT
     a dense `k=4` sub-lattice!) and its extracted mid-isobaths (`contours/strip-densified`) alongside
     `surface/naive` in `viewer-export` and `viewer-export-chart`.
   - Guard `emitExtremaSoundings` in `viewer_data.cpp` with `#147`'s vertex provenance so inserted Steiner
     vertices are never drawn as fake pit/bank chart soundings (`#115`).
3. **End-to-end verification & living docs:**
   - Assert hard product invariants (`originals-exact`, `bracket == 0`, determinism, zero fake extrema
     soundings on Steiner nodes) on both synthetic and real ENC fixture (`tests/fixtures/real/enc_us5ny1cm_sub.chart`).

---

## 2. Guardrails (do NOT break existing contracts)

- **Preserve existing Stage-3 unit tests:** `contourLevels` / `densifyAdaptive` over a caller-supplied
  `TinField` must keep their exact signature and behavior; wire the strip TIN build step cleanly upstream
  (or via a clear high-level pipeline function) so Stage-3 tests stay 100% green without edits.
- **Product TIN vs dense field (`docs/VIEWER.md` rule):** the new viewer surface MUST be the actual
  conforming TIN (`meshNaiveSurface` over the `N_orig + N_ins` mesh), so toggling `Section L` in `/view`
  (fixed in `#145`) slices the exact same triangles that `leadline densify` slices.
- **Performance sanity on real ENC:** test `viewer-export-chart` and `densify` on a real chart (e.g.
  `enc_us5ny1cm_sub.chart` and, if present, a full harbour cell like `data/enc/US409860.chart` or
  `US5NY1CM.chart`) and ensure runtime stays practical (seconds, not minutes — avoid O(N²) all-pairs loops
  over large contour vertex sets; reuse spatial bucketing if a full 50k-vertex ENC needs it).

---

## 3. Verification (`Промер`) & Definition of Done

- **End-to-end invariant tests (`tests/strip_pipeline_test.cpp`, registered in `CMakeLists.txt`):**
  1. On both synthetic curved slope and `tests/fixtures/real/enc_us5ny1cm_sub.chart`:
     - all original chart soundings & contour vertices reproduced with `0.0` deviation;
     - all extracted `.iso` segments satisfy the chart bracket invariant (`0` violations);
     - `0` synthetic extrema soundings emitted on `Inserted` vertices;
     - byte-for-byte determinism across two consecutive `densify` and `viewer-export-chart` runs.
- **CLI & `/view` smoke + visual gate:**
  - Run `leadline densify` (`--naive` vs default strip mode) and `strip_lab` on the real chart; record
    segment counts, `isoStats`, runtime, and held-out contour improvement in §4.
  - Export `/view` scene and render a before/after gate image into `gates/` for author review.
- **Quality gates:** full `( cd build/debug && ctest --output-on-failure )` green (all suites);
  `scripts/lint.sh` clean; `archcheck --duplication src` (if available) stays at `0` duplicate pairs.

---

## 4. Session log (executor fills)

Filled 2026-11-30 by the GLM strip-track run. Oracle captured BEFORE any edit:
`build/leadline densify tests/fixtures/real/enc_us5ny1cm_sub.chart /tmp/densify_stage3_before.iso`
(85 segments, adaptive default) and the `--uniform` twin (638 segments); both reproduced byte-for-byte
after integration (`cmp` OK). Viewer baseline `viewer-export-chart` was byte-deterministic across two
pre-change runs (md5 2f028ea9…) — and post-change runs reproduce it with only the ADDED strip layers
(the naive scene content, including `section_golden.txt`, is byte-unchanged: `cmp` OK).

| # | check / chart | command | result (nodes N->N', runtime, bracketViol, isoStats, offset) | notes |
|---|---|---|---|---|
| 1 | `--naive` byte repro (adaptive) | `leadline densify tests/fixtures/real/enc_us5ny1cm_sub.chart out.iso --naive` | 14 levels / 85 segments, `cmp` == oracle | Stage-3 P1 path untouched (`densifyChart` unmodified); `--uniform` twin also byte-reproduced |
| 2 | strip mode (new default) | `leadline densify <fixture> out.iso` | nodes **127→487** (refined 360, relaxed 0), 14 levels / **320 segments**, 24–33 ms wall, bracketViol 0 | strip-adaptive; `--uniform` twin: 1106 segments. Relaxed=0 honest: the #147 sounding reach (0.65×median link ≈ 3.6 m here) covers no Steiner→sounding pair on this sparse-sounding fixture, so the prior is preserved |
| 3 | strip determinism (CLI) | two consecutive `densify` runs | `.iso` files byte-identical (`cmp`) | plus API-level byte determinism in `strip_pipeline_byte_determinism` (iso 18120 B, scene 99744 B) |
| 4 | viewer-export-chart | `leadline viewer-export-chart <fixture> <outdir>` | 53 ms; probe_scene.js 99744 B, byte-identical across runs; strip layers `surface/strip-tin` (true 487 vertices = N_orig+N_ins) + `contours/strip-densified` + guarded pits/banks present; `section_golden.txt` byte-unchanged | naive mesh content untouched — Section L slices the same triangles `densify --strip` slices (docs/VIEWER.md product rule) |
| 5 | bracket invariant of extracted `.iso` | `tests/strip_pipeline_iso_bracket` | curvy 260 segments, fixture 320 segments — **0 violations** (face-corner bracket + double-barycentric depth at segment midpoint == level) | on both synthetic curvy (FULL chart) and the real fixture |
| 6 | fake extrema guard | `tests/strip_pipeline_no_fake_extrema_on_inserted` | emitted dots = 17 == Original-only extrema count; **2 extrema exist among the 360 Inserted nodes and are skipped by the guard** (non-vacuous) | guard = `ViewerData.originalNodeCount`; legacy default −1 keeps old behaviour byte-identical |
| 7 | originals exact end-to-end | `tests/strip_pipeline_originals_exact` | curvy + fixture: every source node (soundings/contours/walls) exact coords+depths; constraints untouched | production path = FULL chart (no holdout) |
| 8 | full suite + lint | `( cd build && ctest )`; `scripts/lint.sh <files>` | ctest 2/2 (390 unit tests, 0 failed, 82.4 s); lint clean except **pre-existing** `src/main.cpp` `cmdViewerExportVerif` 32 NLOC (line 1007 at handoff, 1097 after insertions — same function, untouched) | `git diff --check` clean |
| 9 | visual gate | `viewer-export-chart` → headless Chrome `gates/148_viewer_strip_chart.png`; `viewer-export` → `gates/148_viewer_strip_synthetic.png` | served from the CLONE on port 8799 (the pre-existing server on 8777 serves the author's workspace — untouched) | screenshots rendered for the author's eyeball; the executor verified the layer/geometry content numerically (rows 4–6), not by eye |
| 10 | full harbour cell | `data/enc/US409860.chart` etc. | n/a — `data/enc/` absent in this clone; nothing downloaded or fabricated | fixture-only result recorded, as TASK.md instructs |

Implementation notes:
- `densify.h/.cpp`: new `StripSurface buildStripSurface(chart, refineParams, relaxParams)` (Stage-3 build
  → #146 → #147; provenance `originalNodeCount`) and `densifyChartStrip(chart, p, adaptive, surfaceOut)`.
  `densifyChart` (naive) and `densifyAdaptive`/`contourLevels` signatures and behavior untouched.
- `main.cpp`: `densify` DEFAULT is the strip path; `--naive` preserves the oracle; `--uniform` keeps its
  stepping meaning in either surface mode (never overloaded). `viewer-export` / `viewer-export-chart`
  emit the strip layers via `emitChartStripScene`; `emitExtremaSoundings` is re-emitted from the strip
  TIN provenance-guarded, so the base emits them with `ViewerOptions::extremaSoundings = false`
  (default true keeps every existing caller byte-identical).
- Mid-refactor the strip layers were briefly written BEFORE `writeProbeJs` — the byte-comparison
  against the pre-refactor scene caught it (24839 B vs 99744 B) and the order was fixed; the shipped
  scene byte-matches the pre-refactor strip scene. Recorded as evidence the byte-determinism gate has
  teeth.
