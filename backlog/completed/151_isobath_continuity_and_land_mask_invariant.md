# 151 — Hard Invariant: Isobath Continuity (No Interior Dangling Ends) & No Isobaths on Land

**Status:** new  
**Area:** `src/densify.{h,cpp}`, `src/contour_tin.{h,cpp}`, `tests/`, `CLAUDE.md`  
**Severity:** P0 (fundamental cartographic invariant violated by current default `densify`)

---

## The Invariant (by definition of an isobath)

An isobath `z = L` on a continuous water surface is a 1-manifold: **it cannot break or terminate in open water.**

1. **Continuity invariant (`dangling_interior_ends == 0`):**
   Every vertex of an extracted isobath polyline at level `L` must have degree `>= 2` (typically `2`, closed loop), **except** endpoints that lie on a legitimate domain boundary:
   - the outer boundary of the TIN / chart frame (a boundary half-edge with no twin face),
   - a wall / break-line (`WALL` / `SLCONS`), or
   - the coastline / land-mask boundary (`LNDARE` / `COALNE`).
   **Zero dangling endpoints (degree = 1) are allowed in open interior water.**
2. **Land-mask invariant (`isobath_on_land == 0`):**
   No extracted underwater isobath (`L > 0`) segment may cross into charted `LNDARE` land polygons.

---

## Observed Violations (2026-12-02)

Visual inspection of `leadline densify` output on real ENC charts (`gates/synth_sections/japan_sections.png`, `greece_sections.png`) immediately exposed both violations:

1. **`densifyAdaptive()` breaks continuity by construction (`src/densify.cpp:71-94`):**
   `leadline densify` defaults to `adaptive = true`, which filters each triangle independently via:
   ```cpp
   if (idx % faceStride(tin, s.face, scale, p) == 0) kept.segs.push_back(s);
   ```
   When a synthetic isobath crosses from a small triangle (`stride = 1`) into an adjacent larger triangle (`stride = 2` or `3`), its segments are dropped mid-water — creating dozens of illegal dangling ends inside the chart.
2. **Isobaths leak onto land (`LNDARE`):**
   On `GR4APP12` (`greece_sections.png`, `x ≈ 14700, y ≈ 23400`), the synthetic `15 m` isobath shoots a sharp spike straight inside the charted `LNDARE` land polygon because `contourLevel()` extracts segments across all CDT faces without masking land faces.

---

## Scope

1. **Add the hard-invariant test first (TDD):**
   - Build a reusable check in `src/validate/` (or `tests/densify_test.cpp` + `tests/strip_pipeline_test.cpp`): stitch extracted `IsoSeg` endpoints per level (using exact quantized/world tolerance consistent with `contour_tin`), count degree-1 vertices, and assert that **every** degree-1 endpoint lies on a TIN boundary edge, wall edge, or land-mask boundary — **`dangling_interior_ends == 0`**.
   - Add a land-mask check asserting zero `L > 0` isobath segments inside `LNDARE` polygons.
   - Verify the new test **FAILS** on today's default `densify` (proving it catches the bug).
2. **Fix `densify` so the invariant holds by construction:**
   - Replace per-face `faceStride` dropping: either make continuous (`--uniform`) extraction the default, OR if adaptive density is kept at all, thin only at the **whole-component / whole-level** granularity (never dropping individual segments of a continuous contour!).
   - Mask out `LNDARE` land faces before/during contour extraction so underwater isobaths terminate cleanly at the coastline/land boundary and never enter land.
   - Verify on synthetic charts (`curvy`, `v2`) AND real ENC charts (`JP44MONC`, `GR4APP12`, `NO5D1211`, `US5BALAD`, `trench_80`) that `dangling_interior_ends == 0` and `isobath_on_land == 0`.
3. **Also clean up the renderer & parser fix found alongside this:**
   - Keep/verify the 4-token `META` fix in `tools/chartio.py` (`scaleX scaleY originX originY`).
   - Fix the inner-bbox clipping bug in `tools/render_synthetic_sections.py` so plotted lines extend cleanly to the axes frame, and regenerate `gates/synth_sections/*.png` to confirm visually that every contour is continuous and stays off land.
4. **Document the invariant in `CLAUDE.md`** under hard invariants alongside `originals-exact == 0` and `bracket == 0`.

---

## Acceptance

- New continuity + land-mask invariant tests pass (`dangling_interior_ends == 0`, `isobath_on_land == 0`) on both synthetic charts and real ENC fixtures (`JP44MONC`, `GR4APP12`, `NO5D1211`, `US5BALAD`).
- Full `ctest` green, `scripts/lint.sh` clean, `archcheck` 0 new clones.
- Regenerated `gates/synth_sections/*.png` show unbroken isobaths terminating only at chart frame / coastline / walls, with zero spikes onto land.
