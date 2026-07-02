# 050 — Interactive viewer, step 1: VTK export for ParaView (zero UI code)

> ✅ **DONE 2026-07-02 — visual gate accepted by author.** Shipped: `src/export/vtk_export.{h,cpp}`,
> CLI `leadline vtk-export`, `tests/vtk_export_test.cpp`, `docs/VIEWER_PARAVIEW.md`, `/view-paraview`.
> Toggle live (≈3.42 m interior, 0 at nodes). Diagnose: `/view-paraview` → open the 4 `.vtk` in ParaView,
> flip `z_naive`↔`z_geomorph`. (See "Status" section below for the shipped detail.)

- Stage: — (visualization tool, outside stage-gate model; reads data from Stages 2–4)
- Module: GATES
- Complexity: medium
- Depends on: 033 (naive/geomorph/confidence/truth as comparison surfaces; `buildStage4Mesh`/`sampleStage4Fields` machinery already in `main.cpp`)
- Blocks: 052
- Start date: 2026-06-20

## Status (implemented, awaiting visual gate from author)
Done: `src/stage4.{h,cpp}` (surface assembly factored out from main, `chart` added),
`src/export/viewer_data.{h,cpp}` (display-refined k×k + edges+types + sparse + truth),
`src/export/vtk_export.{h,cpp}` (4 legacy-ASCII `.vtk`), CLI `leadline vtk-export <outdir>`,
test `tests/vtk_export_test.cpp` (live toggle / consistency at nodes / determinism / counters),
`docs/VIEWER_PARAVIEW.md`, script `scripts/view_paraview.sh` + slash command `/view-paraview`.
Toggle is live: max|z_naive−z_geomorph| ≈ 3.42 m in interior, ==0 at nodes. All tests green.
**Gate open:** author opens in ParaView and drags the slice slider.

## Why
Author needs not PNG renders (agent picks the angle), but the ability to **manipulate the source yourself**:
rotate triangulation, toggle naive/geomorph on one mesh, dynamically move the slice. ParaView gives slice
slider, orbit, and Warp out of the box — only correct files needed. This lets the author CHECK with THEIR OWN EYES
the claim "does thalweg make a difference or not", without RMSE and without trusting the agent. Step 1 gives "eyes"
today; permanent three.js tool — separate task 052.

**This is pure visualization.** Viewer only READS already-computed surfaces and writes
files — no reconstruction logic here. Safe for clean-room.

## What should be visible (author requirements, verbatim)
1. **Truth** (held-out ground truth) and **thinned source chart** overlaid — see what was discarded and what remained in input.
2. **The triangulation itself**: nodes, edges, **constrained-edges in separate color**, walls in separate color.
3. **NAIVE / GEOMORPH toggle on the SAME mesh** — switch coloring/Warp and see the surface change without rebuilding triangulation.
4. **Dynamic slicing**: level slider — drag it, isobath (horizontal surface section) recalculates in real time (in ParaView this is Slice/Contour filter).
5. **3D mouse rotation** (ParaView orbit) — rotate seabed at any angle.

## ⚠️ Critical subtlety (do not implement naively — else toggle is "dead")
At **original TIN vertices** `z_naive == z_geomorph` (== `tin.depth`) by CONSISTENCY invariant:
both surfaces reproduce the source exactly. All naive↔geomorph difference lives **inside faces**
(`anisoEstimateAt` ≠ `baryDepth` in interior; at vertices they coincide). If exporting scalars only to
base CDT vertices, author flips the toggle and **sees zero change** — and reads this as "thalweg makes no
difference", though it's an export artifact, not a finding. This directly sabotages task goals.
**Therefore surface mesh for scalars must be display-refined**: each TIN face is divided k×k (display-only tessellation,
purely for viewing), `z_naive`/`z_geomorph` sampled at each sub-point via existing `baryDepth` / `anisoEstimateAt`.
Base TIN topology (nodes/edges/constrained/walls) goes as **separate** edge layer on top. Refinement is display-only:
it does NOT insert vertices into pipeline, reconstructs nothing, only samples more densely the two already-built surfaces.

## What to do
- **GATES/export** (`src/export/vtk_export.{h,cpp}`, new module next to `writeTin`): hand-rolled
  **legacy ASCII `.vtk`** writer (no XML/base64/zlib → zero new dependencies, determinism trivial).
  Reuse `buildStage4Mesh` (provides `TinField`+`Dcel`+`AnisoField`+`Quantizer`) and
  existing evaluators — do NOT duplicate formulas. Files (exact names → in docs):
  - `tin_surface.vtk` — `UNSTRUCTURED_GRID`: display-refined triangles; `POINT_DATA` three
    scalars on one mesh — `z_naive`, `z_geomorph`, `confidence` (`baryDepth` / `anisoEstimateAt`
    / `confidenceAt` at sub-points). One file, three scalars → switching in ParaView = change
    Coloring/Warp scalar, mesh untouched (requirement 3).
  - `tin_edges.vtk` — `POLYDATA` lines: ALL edges of base CDT; `CELL_DATA` scalar
    `edge_type` ∈ {0 normal, 1 constrained, 2 wall} (from `HalfEdge.constrained/.wall` flags or
    `ConstraintSegment.wall`) → author highlights with Threshold (requirement 2).
  - `truth.vtk` — `STRUCTURED_POINTS` (= image data) from `TruthField`/`GridSpec`; `POINT_DATA` depth.
  - `sparse.vtk` — `POLYDATA` of thinned chart: contours as polylines (+scalar `level`),
    soundings as verts (+depth), walls as polylines (`feature_type` flag) (requirements 1–2).
- **CLI** (`src/main.cpp`): command `leadline vtk-export <outdir>` — run stage4 mesh, write
  all four `.vtk`. Add to usage. Refinement parameter k (default fixed, e.g. 4) — deterministic.
- **TESTS** (`tests/vtk_export_test.cpp`, harness `LL_TEST`): format valid (headers/counters
  match point/cell count), **determinism** (re-export → byte-identical files),
  and **anti-dead-toggle**: at ≥1 interior sub-point `z_geomorph != z_naive` (toggle is live),
  while at base vertices `z_naive == z_geomorph == tin.depth` (CONSISTENCY holds).
- **DOCS** (`docs/VIEWER_PARAVIEW.md`): exact file names and contents; **step-by-step** —
  open `tin_surface.vtk`, `Filters → Slice` (Z axis, drag Origin slider) OR `Contour` by
  `z_naive`/`z_geomorph` (value slider) for dynamic slicing; how to overlay `sparse.vtk`
  and `tin_edges.vtk` and highlight constrained/walls via `Threshold` by `edge_type`; how to make
  `Warp By Scalar` so seabed stands in 3D, and how to toggle `z_naive`↔`z_geomorph` (change
  Coloring/Warp scalar); caveat "advisory reconstruction, NOT navigational depth".
- Record iterations in `TIMELOG.md`.

## Commit order (guide, within per-commit limits)
1. `vtk_export`: `tin_surface.vtk` (display-refined + three scalars on one mesh) + `tin_edges.vtk` + test format/determinism/anti-dead-toggle.
2. `truth.vtk` (structured points) + `sparse.vtk` (polydata) + CLI `vtk-export` + `docs/VIEWER_PARAVIEW.md`. → **GATE step 1**.

## Acceptance (DoD)
- Command `leadline vtk-export <outdir>` writes four `.vtk`; all open in ParaView without fuss.
- **Gate (author checks self):** author opened files, sees triangulation + overlaid sparse + truth,
  drags Slice/Contour slider and section moves in real time, rotates orbit, toggles
  `z_naive`↔`z_geomorph` and **sees surface change** (toggle is live, not dead).
- **Invariant tests:** format valid (counters match); DETERMINISM (byte-identical re-export);
  anti-dead-toggle (geomorph≠naive in interior, ==at base vertices). Gate-PNG not needed for this task —
  its gate is that I OPENED IT MYSELF AND ROTATED IT (task rule).
- (project rule: stage/feature does not exist without visible gate AND invariant test — here
  it's "author rotated in ParaView" + listed format/determinism/live-toggle asserts.)

## Public sources
- **VTK File Formats** — Kitware, *The VTK User's Guide* / file-format specification (legacy ASCII:
  `STRUCTURED_POINTS`, `UNSTRUCTURED_GRID`, `POLYDATA`, `POINT_DATA`/`CELL_DATA`): open public
  standard, https://docs.vtk.org/en/latest/design_documents/VTKFileFormats.html — write per
  public specification, without linking VTK/ParaView itself.
- **Face-marching slicing** — reuse own `src/contour_tin.cpp` (DECISIONS.md §face-marching);
  ParaView Slice/Contour — built-in filters, method is not ours and not proprietary.

## Clean-room notes
- Pure visualization: module only serializes already-built `TinField`/`AnisoField`/`TruthField`/
  `SparseChart` to open format. No reconstruction mechanics, no new geomorphology formulas.
- TIN-only respected: surface mesh is same CDT, only display-refined for dense sampling
  of two already-existing surfaces; `truth.vtk` — held-out truth (STRUCTURED_POINTS only on
  output for viewing), NEVER pipeline input. Regular grid as primary structure still banned —
  here it's only serialization of truth field outward.
- Geometry in `.vtk` — world coordinates in double (output visualization, not predicates);
  orient2d/inCircle stay exact integers, export does not touch them.
- Determinism mandatory (project goal): fixed vertex/face/edge traversal order, fixed k, no
  wall-clock/unseeded randomness → byte-identical files.

## §Self-check (before showing author)
Before claiming "step 1 ready": does the `z_naive`↔`z_geomorph` toggle really change the picture in
ParaView, or did surfaces coincide from missed display-refinement (dead toggle — main trap of this task)?
Do point/cell counters in `.vtk` header match actual data? Are constrained/walls highlighted in separate color,
or is `edge_type` 0 everywhere? Check by hand 2–3 concrete faces (naive vs geomorph in interior should diverge
along synthetic thalweg). That files opened is NOT proof author will see difference.
