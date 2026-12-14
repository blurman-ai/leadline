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

**Build tree:** `view.sh` uses `build/debug` (Ninja) — NOT the `build/` (Makefiles) tree the tools are
often built in. Building `worst_cell`/`point_lab` in `build/` does not rebuild the viewer's `leadline`.

## Scenes — WHICH command draws WHAT (read this before adding a layer)

The viewer renders whatever last wrote `tools/viewer/probe_scene.js`. **There is no single scene**, and
picking the wrong one silently shows a layer that cannot contain the thing being studied:

| command | scene it builds | has a coast? | use for |
|---|---|---|---|
| `viewer-export <outdir> [--surface naive\|canonical\|strip\|tension]` | analytic seabed — `sampleSeabed(SeabedParams{})` (`src/seabed.cpp`): channel + bank + slope + quay | no | the default gate, geomorph/thalweg/classifier layers |
| `viewer-export-insert <outdir> [v1\|v2] [WX WY] [--z p1\|geo\|hss\|case1]` | **verification LabScene** — `buildLabScene()` (`src/seabed_verif.cpp`): coast + Dean nearshore + escarpment + pit + scattered soundings | **yes** (`coastY=70`) | one probe insertion: before/after surfaces, and the `why/*` estimator layers |
| `viewer-export-chart <chart> <outdir>` | a real ENC chart | per chart | real-data checks |

`scripts/view.sh` runs the **first** one by default and therefore **clobbers** a hand-made export. To
view another scene, hand it the command rather than re-exporting afterwards:

```
VIEW_EXPORT="viewer-export-insert tools/viewer v2 198 200" scripts/view.sh
```

The default-visible product surface follows `surface::kDefaultSurfaceMethod` — `tension` since #172,
the same default as `leadline densify` — and `canonical` is emitted alongside it as the explicit
comparison alternative. Override the first surface with `--surface <name>`:

```
VIEW_EXPORT="viewer-export tools/viewer --surface canonical" scripts/view.sh
```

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

## Two different objects: the product (TIN) vs the estimator's field (dense lattice)

Getting these confused produces a picture that answers the wrong question. The vertex count is the tell:

| | the **product** | the estimator's **field** |
|---|---|---|
| what | the TIN — "determine the height, insert one point": before N nodes → after **N+1** | the continuous geomorph read, sampled for display |
| built by | `meshNaiveSurface(mesh, …)` — the TIN itself | `computeViewerData(mesh, truth, **k=4**, …)` → each face split into 16 sub-triangles (~5.5k pts on v2) |
| layers | `surface/before` / `after`, `surface/naive` | `surface/geomorph (lab)`, `surface/thalweg (lab)` |
| use for | anything about an **insertion** or the shipped result | showing how the estimator's read **varies inside a face** |

**Why the field needs the dense lattice** (measured 2026-07-17): `geomorphDepthAt` at a TIN vertex equals
naive **exactly** — 231/231 vertices, worst |dz| = 0.0000 m. Geo differs from naive **only inside faces**,
so a geo surface drawn on TIN vertices would be byte-identical to the naive one. (It also means the
estimator never moves original nodes.)

**`geo` is not a surface the product ships — it is the rule that PICKS the z of an inserted point.**
"naive vs geo" at an insertion is the same point at two heights, both TINs with N+1 nodes — not two
different kinds of surface. Do not reach for the k=4 field to show an insertion.

## Layers in the tree (current)

| group | layer | what |
|---|---|---|
| dem | `dem/true bottom` | held-out truth DEM as a regular grid (reference only, never pipeline input) |
| map | `map/contours` | synthetic test-chart isobaths = CDT input: Douglas-Peucker thinned + pointwise-Chaikin corner-smoothed (086), bright `#ff5bd0` |
| map | `map/contours-raw` | source isobaths **before** generalization (dense, sharp), dim `#6b8aa0` — toggle against `map/contours` to see thinning + smoothing |
| map | `map/soundings` / `-support` | cartographic soundings / neatline edge support |
| map | `map/soundings-pits` / `-banks` | synthetic soundings at triangulation extrema |
| map | `map/walls` / `map/quay` | quay wall break-line (mid-depth) / quay top |
| surface | `surface/tension` (default) / `surface/canonical` / `naive` | `viewer-export` emits the registry default (`surface::kDefaultSurfaceMethod`, `tension` since #172) first — the viewer shows the first surface — and keeps `canonical` second as the explicit alternative (`--surface canonical` makes it first). `naive` stays the raw-P1 reference; lab estimator fields are labelled `(lab)` |
| TIN | `TIN/edges` / `constrained` / `wall-edges` | base CDT edges by type |
| classification | `classification/Wall` | vertical wall faces (from chart walls, not the classifier) |
| classifier | `classifier/Channel` / `Channel (uncert.)` / `Ridge` / `Ridge (uncert.)` / `Bank` / `Pit` / `Slope (background)` / `Flat (background)` | production per-face feature labels (`feature_support::classifyAll` + coherence filter + support split), same code path as the gallery (#111) |
| upscale | `upscale/refine (Steiner)` | inserted refinement points |

### `viewer-export-insert` only — the probe + "why" layers

Emitted by `emitInsertScene` / `emitWhyGeo` in [main.cpp](../src/main.cpp), on the v2 LabScene:

| group | layer | what |
|---|---|---|
| surface | `surface/before` / `after` | naive surface before vs after the one insertion |
| TIN | `TIN/before` / `after` | the retriangulation the insertion caused |
| dem | `dem/truth` | held-out truth DEM (reference only, never pipeline input) |
| insert | `insert/point` | the inserted point at its chosen z |
| why | `why/truth` / `why/naive (P1)` / `why/geo` | **the same (x,y), three depths** — the vertical gap between the markers IS the error, readable by eye. Labels carry the numbers. |
| why | `why/stencil water` / `why/stencil LAND` | the support the MLS estimator **actually fitted** (same `kRingNodes` call + params as `aniso_estimator.cpp`'s `vertexCorrection`, so it is the fitted support, not a lookalike), split at depth ≤ 0. **A non-empty magenta LAND layer is defect #130** — the stencil crossing the coastline and fitting water against backshore. Empty ⇒ geo's error there has some other cause. |

Worked example — the #130 defect on v2's Dean nearshore (46 of 106 support nodes are land):

```
VIEW_EXPORT="viewer-export-insert tools/viewer v2 198 200" scripts/view.sh
```

## How to add a layer

One `emit*` function in [viewer_data.cpp](../src/export/viewer_data.cpp) that calls
`probe.addSegments/addPoints/addPolyline/addFaces/addSurface/addGrid` with an `Attr{"group/name",
color, size, label}` under a `probe.stage("…")` scope, then call it from `cmdViewerExport`. No viewer
JS change needed — the tree is built from the `layer` strings. (Example: `emitRawContours`, added for
the 086 gate.)

## Related

- ParaView path (alternative renderer, VTK): [VIEWER_PARAVIEW.md](VIEWER_PARAVIEW.md).
- Gate philosophy: CLAUDE.md "Working rhythm" + memory `gate-is-3d-viewer`.
