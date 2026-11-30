# 148 — Wire strip densification into `leadline densify` CLI and `/view` gate

- Stage: 4 (product integration & visual gate)
- Module: CONTOUR / EXPORT / TOOLS
- Complexity: medium — wires `#146`+`#147` (`strip_refine` + `strip_relax`) into `src/main.cpp` (`cmdDensify`, `cmdViewerExport`, `cmdViewerExportChart`) and `src/export/viewer_data.cpp` (`emitExtremaSoundings` provenance guard + toggleable strip-densified TIN surface), plus end-to-end invariant tests.
- Depends on: 145, 146, 147
- Blocks: —
- Status: new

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

| # | check / chart | command | result (nodes N->N', runtime, bracketViol, isoStats, offset) | notes |
|---|---|---|---|---|
|   |               |         |                                                              |       |
