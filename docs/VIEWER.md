# VIEWER.md — the interactive three.js gate

The author's **visual gate** is this viewer, not a static PNG: orbit in 3D, toggle layers, and flip
the **naive↔geomorph** radio to see how the surface and synthetic isobaths change when a feature turns
on. "If it can't be seen, it isn't done."

## Launch (the one command)

```
scripts/view.sh                 # build Debug → export data → start local server → open browser
PORT=8888 scripts/view.sh       # different port (default 8777)
```

It is idempotent: rebuilds (no-op if current), re-exports, reuses an already-running server on the
port. URL: `http://localhost:8777/viewer.html`. Stop the server: `kill $(cat /tmp/leadline_viewer.pid)`.

Pure visualization — the viewer only **reads** already-computed data; it never reconstructs geometry
(logic in C++, plotting/rendering only in JS, per CLAUDE.md).

## How data is exported

`scripts/view.sh` runs one binary command:

```
leadline viewer-export tools/viewer
```

→ [src/main.cpp](../src/main.cpp) `cmdViewerExport`. It writes two files into `tools/viewer/`:
- **`probe_scene.js`** — `window.LEADLINE_PROBE = {bbox, stages, landmarks, surfaces, grids, layers}`
  (one JSON object). This is the whole scene the viewer renders.
- **`section_golden.txt`** — golden cross-section for the section test.

### The pipeline that fills the scene

1. `buildStage4Mesh(truth, 6250.0)` — sparse chart **with contour generalization** (086,
   ε≈0.3 mm × 6250 ≈ 1.9 m) → CDT → naive/geomorph surfaces. This is the displayed mesh.
2. `buildViewerData(mesh, truth, opts, probe)` — BASE scene: DEM grid + thinned contours + soundings +
   walls + the **naive** surface. Returns a `ViewerData` (also used for VTK/golden).
3. `emitRawContours(probe, buildStage4Mesh(truth, 0.0))` — overlay of **un-generalized** contours
   (086 gate: raw vs thinned, see Layers).
4. `emitUpscaleScene(mesh, truth, probe)` — geomorph + thalweg surfaces (on a dense k=4 lattice),
   TIN edges by type, feature-classification faces, vertical wall faces, "fly here" landmarks.
5. `upscalePhasesToProbe(mesh, probe)` — Steiner refine points as their own layer.

Everything is drawn **through a `Probe`** ([src/debug/probe.h](../src/debug/probe.h)): the code adds
named primitives/surfaces/grids; each `layer` string `"group/name"` becomes a checkbox in the tree.
`NullProbe` (default) is a no-op so the pipeline stays byte-identical without instrumentation.

The actual scene-building code is [src/export/viewer_data.cpp](../src/export/viewer_data.cpp)
(`buildViewerData`, `emitUpscaleScene`, `emitRawContours`, the `emit*`/`collect*` helpers).

## Layers in the tree (current)

| group | layer | what |
|---|---|---|
| dem | `dem/true bottom` | held-out truth DEM as a regular grid (reference only, never pipeline input) |
| map | `map/contours` | synthetic test-chart isobaths = CDT input: Douglas-Peucker thinned + pointwise-Chaikin corner-smoothed (086), bright `#ff5bd0` |
| map | `map/contours-raw` | source isobaths **before** generalization (dense, sharp), dim `#6b8aa0` — toggle against `map/contours` to see thinning + smoothing |
| map | `map/soundings` / `-support` | cartographic soundings / neatline edge support |
| map | `map/soundings-pits` / `-banks` | synthetic soundings at triangulation extrema |
| map | `map/walls` / `map/quay` | quay wall break-line (mid-depth) / quay top |
| surface | `surface/naive` / `geomorph` / `thalweg` | the toggleable surfaces (the naive↔geomorph gate) |
| TIN | `TIN/edges` / `constrained` / `wall-edges` | base CDT edges by type |
| classification | `classification/Wall` | vertical wall faces (from chart walls, not the classifier) |
| classifier | `classifier/Channel` / `Channel (uncert.)` / `Ridge` / `Ridge (uncert.)` / `Bank` / `Pit` / `Slope (background)` / `Flat (background)` | production per-face feature labels (`feature_support::classifyAll` + coherence filter + support split), same code path as the gallery (#111) |
| upscale | `upscale/refine (Steiner)` | inserted refinement points |

## How to add a layer

One `emit*` function in [viewer_data.cpp](../src/export/viewer_data.cpp) that calls
`probe.addSegments/addPoints/addPolyline/addFaces/addSurface/addGrid` with an `Attr{"group/name",
color, size, label}` under a `probe.stage("…")` scope, then call it from `cmdViewerExport`. No viewer
JS change needed — the tree is built from the `layer` strings. (Example: `emitRawContours`, added for
the 086 gate.)

## Related

- ParaView path (alternative renderer, VTK): [VIEWER_PARAVIEW.md](VIEWER_PARAVIEW.md).
- Gate philosophy: CLAUDE.md "Working rhythm" + memory `gate-is-3d-viewer`.
