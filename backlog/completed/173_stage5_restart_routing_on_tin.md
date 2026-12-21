# 173 — Stage 5a: TIN passability classifier and face-dual route planner

> **Closed 2026-12-21: `src/routing/` (`PassabilityField` in the three BRIEF §6 modes, deterministic face-dual Dijkstra with wall/land barriers) is part of `leadline_product`; the five invariant tests are in `tests/routing_test.cpp`.**

- Stage: 5
- Module: `src/routing/` (new, in `leadline_product`)
- Depends on: #171 (product `ConfidenceField`), #172 (`tension` product default)
- Blocks: #242 (Stage 5b CLI & three-mode gate figure), #246 (web routing layer)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/routing/passability_types.h` (new), `src/routing/passability.{h,cpp}` (new), `src/routing/route_types.h` (new), `src/routing/route.{h,cpp}` (new), `CMakeLists.txt`, `tests/routing_test.cpp` (new)

## Goal

Implement the C++ core of Stage 5 ([BRIEF.md §0.5, §6 Stage 5](../../BRIEF.md)): evaluate vessel under-keel clearance (`UKC`) and advisory passability over the product TIN in three comparison modes (`RawChart`, `Naive`, `Advisory`), and plan a minimum-cost route across the TIN face-dual graph without ever constructing a depth raster or crossing walls/land.

*(Absorbs legacy June specs #034 and #035, updated to the current `SurfaceBuild` and `ConfidenceField` product APIs.)*

## Design & API (follow `docs/ENGINEERING.md`: one public type per header, ≤ 4 params, no `std::span`)

1. **Passability (`src/routing/passability_types.h`, `src/routing/passability.{h,cpp}`).**
   - Public citations already in `DECISIONS.md` (2026-06-27): UKC clearance `depth - draft - ukcMargin` per **PIANC Report n°121 (2014)**; advisory uncertainty transfer per `ConfidenceField` (#171/#208).
   - `enum class AppraisalMode : std::uint8_t { RawChart = 0, Naive = 1, Advisory = 2 };`
   - `enum class PassabilityStatus : std::uint8_t { NoGo = 0, Caution = 1, Go = 2 };`
   - Parameters (`draft > 0`, `ukcMargin >= 0`, `lowConfCutoff` in `(0, 1]`, defaults `12.5`, `1.0`, `0.55`):
     - Point/face classification rule:
       - `clearance = effectiveDepth - draft - ukcMargin`;
       - `clearance < 0.0` → `NoGo`;
       - `clearance >= 0.0 && confidence < lowConfCutoff` → `Caution` (low confidence is **never** silently promoted to `Go`);
       - `clearance >= 0.0 && confidence >= lowConfCutoff` → `Go`.
   - Per-face evaluation across the three modes (water faces only; `landMask[f]` or degenerate wall faces are always `NoGo`):
     - **`RawChart`**: conservative chart band rule — if the face centroid lies inside one or more `chart.depare` polygons, `effectiveDepth` is the minimum `zmin` of enclosing polygons (conservative shallow bound of the band, e.g. `10 m` on a `10–20 m` DEPARE → `NoGo` for `12.5 m` draft); if no `DEPARE` polygon encloses the face, fall back to the minimum depth of the face's three vertices on the raw base CDT (`min(z0, z1, z2)`). `confidence = 1.0`.
     - **`Naive`**: evaluated on `buildSurface(chart, surface::SurfaceMethod::Naive, surfaceParams)`. `effectiveDepth = min(z0, z1, z2)` of the TIN triangle (safe-side face depth); `confidence = 1.0` (naive has no uncertainty awareness).
     - **`Advisory`**: evaluated on `buildSurface(chart, surface::kDefaultSurfaceMethod, surfaceParams)` (`tension`) + `ConfidenceField(chart, surface.tin, surface.originalNodeCount)`. `effectiveDepth = min(z0, z1, z2)` of the TIN triangle; `confidence` = minimum `ConfidenceField::atWorld` across the face's three vertices and centroid.
2. **TIN Face-Dual Route Planner (`src/routing/route_types.h`, `src/routing/route.{h,cpp}`).**
   - Public citations already in `DECISIONS.md` (2026-06-27): **He et al. 2024** (*Ocean Eng.* 312:119172) + **Mannarini et al. 2016** (VISIR-I, *GMD* 9:1597–1625), adapted as leadline's documented advisory construct on a TIN.
   - Graph: nodes are water TIN faces with status `Go` or `Caution` (`NoGo` and `landMask` faces blocked). Two faces are adjacent across a shared interior TIN edge **only if** that edge is **not** a wall/coastline constraint (`Dcel` wall/coastline break is strictly impassable).
   - Edge cost between adjacent face centroids `cA`, `cB` (in world metres):
     `cost = distWorldM(cA, cB) * (1.0 + cautionPenalty * (1.0 - 0.5 * (confA + confB)))`
     where `cautionPenalty = 0.0` in `RawChart`/`Naive` and configurable (default `2.0`) in `Advisory`.
   - Deterministic Dijkstra / A* with tie-breaking by face index (no pointer/hash-map order). Start and goal given in world metres `(x, y)` → located via exact `locateFace(dcel, q.toGrid(x, y))`. Returns empty route (`found = false`) if start/goal face is `NoGo`/outside TIN or no passable path exists.
   - Every public header and result carrier includes the constant caveat string:
     `"ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH"`.

## Definition of Done

- [x] `src/routing/*` compiled in `leadline_product` (no dependency on `leadline_lab`).
- [x] Unit & invariant tests in `tests/routing_test.cpp` (`LL_TEST`):
  1. **Monotonicity:** increasing `draft` or `ukcMargin` never upgrades `NoGo -> Caution/Go` or `Caution -> Go`.
  2. **Confidence transfer:** `clearance >= 0` with `confidence < lowConfCutoff` yields `Caution`, never `Go`.
  3. **Wall barrier:** a route cannot cross a `Wall` constrained edge even when depths on both sides are deep (`Go`).
  4. **Three-mode separation fixture:** on a `DEPARE 10–20 m` channel scene with `12.5 m` draft (`ukcMargin = 0.5`), `RawChart` returns `found == false` (conservative rejection), while `Advisory` finds a deterministic route with finite clearance and confidence in `(0, 1]`.
  5. **Determinism:** repeated calls return identical face sequences, coordinates, clearances, and total cost.
- [x] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green. (Scoped lint, archcheck and the full `ctest` suite are green; the whole-tree lizard gate fails on pre-existing `#238` functions, not on `src/routing/`.)
