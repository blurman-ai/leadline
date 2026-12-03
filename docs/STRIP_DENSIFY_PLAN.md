# Strip-Based TIN Densification Plan (Executor Guide)

_Created: 2026-11-30._

> **Status 2026-12-03: historical design document, not the active default.** The strip path remains an
> experimental opt-in because the 15-pair corpus measured its ears-only default as worse than naive P1
> (geomean 1.050) and its best knob combination as only corpus-neutral (1.003). Do not treat this file's
> "active development track" wording as current. The active insertion candidate is greedy edge-split +
> immediate local relaxation (`backlog/glm/greedy_edge_split/REPORT.md`), which still needs production
> modularization and the corpus Band-5 promotion measurement.

This document defines the active development track for moving `leadline` out of single-point estimator
stalemate and into **product-level isobath densification on general curved slopes** (with soundings,
coastlines, and real S-57 charts).

It is written to give the implementing agent clear concrete deliverables and hard safety invariants, while
leaving **deliberate engineering freedom** on local geometric heuristics and thresholds so no task becomes
artificially unsatisfiable.

---

## 1. Why the previous loop stalled — and what changes now

1. **Production `refine()` (`src/interpolate/refine.cpp`) inserts face centroids at `z = baryDepth` (P1).**
   Subdividing a triangle in its own plane leaves the surface unchanged (`0.00 m` delta) and leaves
   chord-sagging angular isobaths on curved slopes untouched, while skipping flat contour-bend triangles
   (`L1-L1-L1` "ears") completely.
2. **Global coefficient tuning on local point estimators hit a measured ceiling (~1.25%, #131/#132).**
   Meanwhile, cross-sections and 3D views were decoupled from the actual strip geometry being constructed.
3. **New focus:** build densification around **the strip between adjacent charted isobaths `(L1, L2)` on
   curved terrain**, materialized strictly as **free TIN vertices** (never synthetic constrained edges),
   reconciled with point soundings (`SOUNDG`) via bounded relaxation, and judged by how accurately a
   **held-out contour** is recovered in plan and in cross-section.

---

## 2. Ticket sequence (execute in order)

Step-by-step operator runbook with ready-to-paste prompts and acceptance checks:
**[backlog/EXECUTION_QUEUE.md](../backlog/EXECUTION_QUEUE.md)**.

| Ticket | Title | Deliverable |
|---|---|---|
| **#145** | Strip inspector & hidden-isobath benchmark | Curved-slope test scene + real-chart contour hold-out benchmark + 3-panel vector view (plan + cross-strip section + along-strip section) + multi-surface section fix in `viewer.js`. |
| **#146** | Strip-aware TIN densification on curved slopes | Insert free TIN vertices to break flat contour-bend ears (`L1-L1-L1`) and long spanning faces (`L1-L2`), assigning `z` from the strip distance profile (`hormann_profile`). |
| **#147** | Sounding-aware elastic strip relaxation | Add `Original` vs `Inserted` vertex provenance, coastline/wall stencil barrier, and deterministic bracket-clamped relaxation so inserted strip vertices smoothly respect interior `SOUNDG` depths. |
| **#148** | Wire strip densification into `densify` & `/view` | Connect the strip-densified TIN to the `leadline densify` CLI and `/view` layers (keeping naive P1 available for side-by-side comparison). |

Related background tasks absorbed or leveraged by this track: `#091` (Hormann profile, done), `#092`
(contour graph/correspondence), `#115` (vertex provenance), `#124` (real-chart decimation), `#128`
(curvy synthetic contours), `#130` (coastline barrier), `#136` (elastic heights).

---

## 3. Non-negotiable invariants vs Executor freedom

### Hard invariants (MUST hold on every task — zero exceptions)

1. **TIN-only, no raster grids in the pipeline** (`CLAUDE.md` §2). Dense grids exist only as held-out
   synthetic validation truth, never as pipeline input.
2. **Exact integer predicates, no synthetic constrained edges** (`CLAUDE.md` §2–3).
   - Chart coordinates are `int64_t` grid integers (`Point{x, y}`). Convert world metres via `Quantizer`
     (`toWorldX`, `toWorldY`, `scaleX()`, `scaleY()` — note: single `scale()` does not exist).
   - Inserted points are **free Steiner vertices** on the integer grid (strictly inside faces or cleanly
     deduplicated), NEVER added to `CdtInput::constraints`.
3. **Originals immutable (`movedSourceVertices == 0`)**: every original chart contour, sounding, and wall
   vertex keeps its exact coordinates and exact depth.
4. **Bracket safety (`bracketViolations == 0`)**: every inserted or relaxed vertex in a strip `(L1, L2)`
   stays within `[L1, L2]` (and never crosses `z <= 0` land from water).
5. **Determinism**: identical inputs and flags produce byte-identical outputs (no RNG without fixed math
   hash, no pointer/hash-map iteration order, no timestamps).
6. **C++ logic, thin plotting** (`CLAUDE.md`): all geometry, section sampling, and metrics live in C++;
   Python/JS scripts only render exported coordinates/numbers. Tools print **raw numbers**, never boolean
   verdict strings (`PASS`/`IMPROVED`).

### Deliberate executor freedom (where you MAY adapt)

- **Do NOT get stuck on brittle thresholds.** None of `#145`–`#148` impose invented magic accuracy cutoffs.
  First measure and print the **Naive P1 baseline**, then demonstrate clear directional improvement on the
  scoped strip population without regressions on invariants.
- **Population scoping:** on real S-57 charts, contours are often open arcs that stop at chart borders or
  walls. Always separate the **bracketed strip interior** (where both `L1` and `L2` bound the region) from
  **unbounded/border segments** in printed tables so border fallout does not mask or fake strip behavior.
- **Heuristic adaptation:** if a suggested placement rule (e.g., chord midpoint vs face centroid) or weight
  formula misbehaves on curved bends or open contour ends, look at the `#145` cross-sections, adapt the
  formula within the hard invariants above, and record what changed and why in the ticket's session log.

---

## 4. Build, test, and style quick-reference

```bash
# Configure & build (Debug is the default working tree)
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug

# Run tests (CMake 3.18 compatible — cd into build dir)
( cd build/debug && ctest --output-on-failure )

# Lint staged/changed C++ files in src/ and tests/ before finishing
scripts/lint.sh
```

- **Toolchain subset:** C++2a compatible with GCC 8.3+ (avoid `<concepts>`, `<ranges>`, `<span>`).
- **Code style:** `.clang-format` (Allman braces, 2-space indent, 120 cols); types `PascalCase`,
  functions/methods `lowerCamelCase`, class private fields `name_`, passive struct fields `name`.
- **Complexity gates (`lizard` on `src/` and `tests/`):** function NLOC ≤ 30, CCN ≤ 15, max parameters ≤ 5
  (pack options into a small `struct` when > 4 parameters are needed).
- **Existing modules to reuse (check before writing helpers):**
  - `src/geomorph/contour_graph.h` & `src/geomorph/contour_correspondence.h` (`buildContourGraph`, `nearestPointOnLines`)
  - `src/interpolate/hormann_profile.h` (`buildLevelLines`, `hormannAt`, `hormannAtDepth`)
  - `src/geomorph/skeleton.h` (`contourSkeleton`, `floodFlatClass`)
  - `src/contour_tin.h` (`contourLevel`, `contourLevels`) & `src/validate/iso_eye.h` (`isoStats`, `toSegments`)
  - `src/interpolate/sample.h` (`baryDepth`, `sampleDepth`) & `src/validate/geometry_snapshot.h` (`captureSnapshot`, `diffSnapshots`)
