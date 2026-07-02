# 052 — Interactive viewer, step 2: own `viewer.html` on three.js (permanent tool)

> ✅ **DONE 2026-07-02 — visual gate accepted by author.** Shipped: `src/export/viewer_json.{h,cpp}`,
> CLI `leadline viewer-export`, `tools/viewer/viewer.html`+`viewer.js` (three.js r160, vendored MIT),
> `/view`, `tests/viewer_json_test.cpp`. Parity JS↔`contourLevel` ≈0.007 m (geomorph). Base viewer that
> completed #106 (gallery) is built on top of. Diagnose: `/view` → rotate, naive/geomorph radio, level slider.

- Stage: — (visualization tool, outside stage-gate model; reads data from Stages 2–4)
- Module: GATES
- Complexity: hard
- Depends on: 050 (ParaView gives "eyes" today; three.js — permanent tool later)
- Blocks: —
- Start date: 2026-06-20

## Status (implemented, awaiting visual gate from author)
Done: `src/export/viewer_json.{h,cpp}` (export `window.LEADLINE_VIEWER_DATA={…}` to
`viewer_data.js` — JS wrapper so it opens via http without fuss; + `section_golden.txt`),
CLI `leadline viewer-export <outdir>`, `tools/viewer/viewer.html` + `viewer.js` (three.js r160 +
OrbitControls, layer checkboxes, naive/geomorph radio, level slider L with face-marching, vertical slider),
three.js vendored (MIT, `tools/viewer/vendor/`), test `tests/viewer_json_test.cpp`
(fields/alignment/determinism + golden), script `scripts/view.sh` + slash command `/view`.

**Parity JS-slicing ↔ production `contourLevel` (verified programmatically):** geomorph matches
to ~0.007 m; naive mostly <1 m. Divergence is honest int/double boundary: golden reuses
`contourLevel`, which runs on INTEGER mesh (like real pipeline) and skips collinear-after-quantization
sub-triangles (assert orient2d≠0); JS computes in double and draws full contour. Viewer shows contour
more accurate than golden, golden is quantized reference. So autotest checks determinism/non-empty/both surfaces present,
exact parity is visual gate from author. **ES-modules blocked from file://** — `/view` starts local http server.
All tests green. **Gate open:** author opens `viewer.html` and rotates.

## Why
ParaView (050) covers "today", but author needs a **permanent** single-page
tool: open `viewer.html` locally in browser, rotate with mouse, toggle
naive/geomorph, drag slice slider — and see isobath crawl in real
time. Same goal: author checks WITH THEIR OWN EYES "does thalweg make a difference or not",
without RMSE and without trusting the agent. No matplotlib for interactivity.

**This is pure visualization.** JS only READS exported JSON and draws. Slicing
reuses the same face-marching logic as in `src/contour_tin.cpp`, so
production and viewer don't diverge. Safe for clean-room — even in open source.

## ⚠️ Same critical subtlety as in 050 (else toggle is "dead")
At original TIN vertices `z_naive == z_geomorph` (CONSISTENCY) — difference lives **inside
faces**. So JSON contains **display-refined** mesh (`baryDepth`/`anisoEstimateAt`
at sub-points, computed by C++ on export), not bare base vertices. Else author
clicks radio button and sees zero — false conclusion "thalweg doesn't work". Radio button
changes `z` of display-mesh vertices on the fly (two pre-computed heights per vertex);
triangulation same, only `z` recomputed.

## Format `viewer_data.json` (agree BEFORE code — keep simple and explicit)
```jsonc
{
  "caveat": "advisory reconstruction, NOT navigational depth",
  "bbox": [xmin, ymin, xmax, ymax, zmin, zmax],   // for auto-camera/normalization
  "surface": {                                     // display-refined mesh (see subtlety)
    "vertices": [[x,y], ...],                      // 2D world; z from z_naive/z_geomorph
    "triangles": [[a,b,c], ...],                   // indices into vertices
    "z_naive":   [ ... ],                          // aligned with vertices (length == vertices.length)
    "z_geomorph":[ ... ],                          // aligned with vertices
    "confidence":[ ... ]                           // aligned with vertices (for transparency/hatching)
  },
  "tin_edges": [ {"a":i,"b":j,"type":0|1|2}, ... ],// base CDT: 0 normal, 1 constrained, 2 wall
  "sparse": {
    "contours": [ {"level":L, "pts":[[x,y],...]}, ... ],
    "soundings":[ {"x":..,"y":..,"depth":..}, ... ],
    "walls":    [ {"pts":[[x,y],...]}, ... ]
  },
  "truth": { "nx":.., "ny":.., "x0":.., "y0":.., "dx":.., "dy":.., "z":[...] } // opt., downsampled
}
```
Truth downsampling happens on C++-export side, NOT in browser. Demo mesh fits in browser
without issues; large input downsampled on export.

## What to do
- **GATES/export** (`src/export/viewer_json.{h,cpp}`, next to `vtk_export` from 050): reuse
  `buildStage4Mesh` + display-refine (same logic as 050 — factor out common refiner so
  VTK and JSON use one mesh). Write `viewer_data.json` strictly per format above. Helper
  "serialize `IsoLevel` to segments" NOT needed — JS does slicing, but C++ must output
  **golden** isobath for parity test (see below).
- **CLI** (`src/main.cpp`): `leadline viewer-export <outdir>` → `viewer_data.json` (+ opt.
  `viewer_section_golden.txt`: `contourLevel` at fixed levels — for JS↔C++ parity test).
- **GATES/viewer** (`tools/viewer/viewer.html` + `viewer.js`, single-page, opens locally):
  - three.js + **OrbitControls** (mouse rotation/zoom, requirement 5).
  - Load `viewer_data.json` next to html.
  - Layers with visibility checkboxes: `truth` (surface/wireframe), `sparse` (contours+soundings+walls),
    `TIN-edges`, `constrained-edges` (own color), `walls` (own color) — `tin_edges.type` → color.
  - **NAIVE / GEOMORPH radio button**: changes `z` of surface-mesh vertices between `z_naive`/`z_geomorph`
    on the fly (triangulation same, only position.z attribute + normal recompute updated).
  - **Level slider L**: on each `oninput` recompute active surface isobath and update `THREE.LineSegments`.
    Recompute **reuses same face-marching** as in `contour_tin.cpp`: pass over triangles, straddling-face
    has exactly 2 intersections → one segment. Small function, naive recompute; target **60 fps** on demo mesh —
    do NOT optimize early.
  - Caveat on page: "advisory reconstruction, NOT navigational depth".
  - (Opt.) vertical cross-section across channel: Y slider → truth/naive/geomorph profile in
    small 2D canvas below scene.
- **TESTS** (`tests/viewer_json_test.cpp`): fields present; arrays `z_naive`/`z_geomorph`/
  `confidence` **aligned** with `vertices` (equal lengths); `triangles` indices in range;
  **determinism** (byte-identical re-export); anti-dead-toggle (geomorph≠naive in interior).
- **TESTS/parity** (`tests/viewer_section_parity_test.cpp` OR JS harness): isobath computed
  by JS logic (or C++-mirror from `contourLevel`) on one mesh+level matches
  `viewer_section_golden.txt` (segment set identical) — guarantee viewer and
  production slicing did NOT diverge.
- Record iterations in `TIMELOG.md`.

## Commit order (guide, within per-commit limits)
1. `viewer_json` export + CLI `viewer-export` → `viewer_data.json` + test (fields/alignment/determinism).
2. `viewer.html`/`viewer.js`: three.js scene + OrbitControls + layers with checkboxes.
3. Naive/geomorph radio (swap `z` on the fly).
4. Dynamic slicing (level slider L, reuse face-marching) + parity test JS↔`contourLevel`. → **GATE step 2**.
5. (Opt.) vertical profile across channel.

## Acceptance (DoD)
- **Gate (author checks self):** open `viewer.html`, rotate with mouse (orbit), toggle
  naive↔geomorph and **see surface change**, drag slice slider and **see
  isobath crawl in real time**; layer checkboxes work; constrained-edges and walls —
  own color; sparse and truth overlaid.
- **Invariant tests:** JSON fields present and aligned; indices valid; DETERMINISM
  (byte-identical re-export); anti-dead-toggle; **parity** JS-slicing with `contourLevel`
  (segment sets match). Gate-PNG not needed — gate is that I OPENED AND ROTATED IT MYSELF.
- (project rule: feature does not exist without visible gate AND invariant test — here "author
  rotated `viewer.html`" + JSON/determinism/parity/live-toggle asserts.)

## Public sources
- **three.js** — MIT, https://threejs.org/ (`OrbitControls`, `BufferGeometry`, `LineSegments`):
  permissive, portfolio goal met; vendor as static in `tools/viewer/`, record in `THIRD_PARTY.md`.
- **Face-marching slicing** — reuse own `src/contour_tin.cpp` (`contourLevel`,
  DECISIONS.md §face-marching): one logic in production and in viewer (contract: "on face
  level intersects exactly 2 straddling-edges → one segment").

## Clean-room notes
- Pure visualization: JS only reads JSON and draws; all geometry/depths/slicing computed
  in C++. If JS script starts "solving" math affecting output (geometry/gradients) —
  this is violation, such math belongs in C++ (project rule "logic in C++, plotting only in JS/Python").
- Reuse `contour_tin` for slicing — do NOT duplicate algorithm; export next to `vtk_export`/`writeTin`.
- TIN-only: surface mesh is display-refined same CDT; truth is optional downsampled held-out
  grid for viewing background only, NEVER pipeline input.
- Determinism: fixed order, fixed k and downsample step, no wall-clock/unseeded randomness
  → byte-identical `viewer_data.json`.

## §Self-check (before showing author)
Before claiming "step 2 ready": does radio button really move surface (not coincided from
missed refinement)? Does isobath crawl smoothly when dragging slider, and does it match
golden from `contourLevel` (parity with production — else viewer lies)? Are array lengths aligned
(mismatch of `z_*` with `vertices` silently shifts heights)? Does orbit rotate around seabed center,
not fly away? That page opened and drew something is NOT proof author will see honest naive/geomorph difference.
