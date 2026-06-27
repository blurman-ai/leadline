# 106 — Gallery 3D viewer: map list + layers source/TIN/classifier + interactive profile by two clicks

- Stage: — (visualization tool, outside stage-gate; reads data from Stages 2–4 + classifier #103)
- Module: GATES
- Complexity: hard
- Depends on: 052 (three.js viewer — render/export base), 103 (classifier: classifyAll + featureSupported), #6 (section_profile — profile golden standard)
- Blocks: —
- Start date: —

## State
WIP. Code + invariant tests ready and green; **visual gate with author** (open `gallery.html`,
rotate, probe sections). Start date 2026-06-26. Author's decisions (via questions): scope = non-empty
maps + cap (filter `<50` faces, log skips); classifier extracted to `src/` module; gallery on
current **probe path** (reuse generic renderer viewer.js), not old ViewerData-JSON.

## Implemented (2026-06-26) — built Debug, tests green
- **Classifier extracted to shared module** `src/geomorph/feature_support.{h,cpp}`: `classifyAll` +
  `Support`/`makeSupport`/`featureSupported` + `chartLevelsUnique` (was duplicate in `inspect_at` and
  `geometry_inspection_export`). `geometry_inspection_export` switched to module; **`inspect_at` (wip
  #103) NOT touched** — left its local copy to avoid refactoring mid-someone-else's wip feature (spot
  follow-up). Module parity with old code verified **by faces on real map** (US5NY1CM): Channel
  sup 2317/2317, uncert 1184/1184, Ridge 2090/2090 / 718/718, Bank 1301, Pit 43, Slope 32087, Flat 8650 —
  matched exactly; census supported=4407 matched.
- **`leadline gallery-export <outdir> <chart...>`** (`src/export/gallery_export.{h,cpp}`): per map —
  probe scene (source+TIN from `buildViewerData`, like `viewer-export-chart`) + classifier layer
  (8 sub-layers, Channel/Ridge split supported/uncertain via `featureSupported`) -> `gallery/<cell>.js`
  (`window.LEADLINE_GALLERY["<cell>"]`); profile-golden `gallery/<cell>.section.txt` (sampleDepth on TIN
  along bbox diagonal); common `manifest.js`. Empty/<50 faces/unreadable — skip with log. Byte-for-byte
  determinism.
- **`writeProbeJs` overload** with arbitrary LHS (additive) — old 2-arg path delegates, `viewer.html`
  byte-identical (`window.LEADLINE_PROBE={"bbox"...` confirmed).
- **`tools/viewer/gallery.{html,js}`** (separate from 052, viewer.js unchanged): map picker from manifest
  (script loading on choice, scene rebuild), generic probe renderer (surfaces/grids/layers,
  checkbox tree), vert. exaggeration, OrbitControls; **section by two clicks** (raycast on naive surface
  -> A,B -> `sampleProfile` barycentric on naive display-mesh -> inset-canvas depth-vs-distance +
  3D line on seabed). Clean sampler `profile_sample.js` imported by both browser and node (`package.json`
  type:module).
- **`scripts/gallery.sh`** (build -> gallery-export by CAP/list -> serve.py -> open gallery.html);
  CAP=12 default, `BUILD=build/release BUILD_TYPE=Release` for big batch.

## Invariant tests (both in ctest, green)
- `tests/gallery_export_test.cpp` (C++): manifest non-empty, per-cell global + classifier layer + naive
  surface present, **determinism** (byte-for-byte re-export), profile-golden non-empty, empty map skipped.
- **JS↔C++ parity** (`tools/viewer/profile_parity_test.mjs` + `tests/gallery_profile_parity.sh`,
  ctest `gallery_profile_parity`, node-guarded in CMake): on fixture chart JS `sampleProfile` matched C++
  golden — 100% probes, maxErr 0.0003 m. On 4 real maps (US5NY1CM/FL1EA/NY01M/CA14M up to 132k faces):
  100% probes, maxErr ≤ 0.034 m (difference = query quantization in C++, not "JS calculates its own").

## Self-check (headless, before showing author)
- Profile: JS == C++ golden on 4 real maps (100%, ≤3.4 cm) — section doesn't lie. ✓
- Classifier 3D == 2D census/mapdump by faces (matched exactly). ✓
- Picker really reloads: 4 cells -> different bbox/naive-meshes/layer sets. ✓
- Old `viewer.html` intact (probe-prefix byte-identical). ✓
- Export determinism (byte-for-byte). ✓
- **Author's eyes (not machine):** does raycast really hit seabed on clicks; readability of inset graph
  and 3D line; color match of classifier with 2D map; smoothness of map switching. This is gate
  of 052-doctrine — "author looks with own eyes". Live gallery already in `tools/viewer/` (4 maps) + `scripts/gallery.sh`.

## Perf note (honestly)
Classifier (`classifyFace` on faces) heavy: large ENC cell in Debug 10–60 s (US3AK12M >60 s,
US3CA14M 132k faces). "All 581" — this is Release batch in minutes, not Debug. So default CAP=12 and
script knows Release. Not bug, cost of classifier feature.

## Gate iteration 1 (2026-06-26): "result is horrible" -> render-fix
Author ran it, said "horrible". Took headless screenshots (chromium --headless=new --use-gl=swiftshader)
and compared with analytical `/view` reference: reference has readable 3D relief (channel/banks/wall), gallery —
**flat blurry faceted sheet**. Two reasons, both render-side (NOT data):
1. fixed vert ×8 on 0–30 m harbor over 8-km span = ~3% relief -> flat; on 0–4 km offshore =
   spikes. -> **auto-vertical**: normalize relief to ~18% horiz. span on EACH map (×40 for harbor,
   ×7 for deep). Slider to ×80.
2. naive-mesh faceted (3 vert/face, flat shading "crumpled paper") -> **smoothNormals**: average
   normals by matching world positions (Gouraud), geometry unchanged (section/parity intact).
Did NOT add geomorph surface: at k=4 this **80 MB and 83 s per map** — kills gallery idea itself (browse
581 maps); smooth geomorph — for single `/view`, not gallery. Auto-vertical + smooth-shading gave
reference-comparable quality for pennies (JS-only, no re-export). Screenshots before/after — to author in chat.
Parity/ctest after fix green (fix doesn't touch sample/data).

## NEW (original specification below)

## Why (author's request, sense verbatim)
I want **gallery**: list of maps, pick any — rotate it in 3D. And three layers to choose: **source data**
(contours/soundings/shore), **TIN** (mesh itself), **classifier** (channels/ridges/banks/pits/slope/flat,
with confident/uncertain). Plus — **interactively build vertical profile (section) by two points**: tap
two points on seabed — under scene draws section depth-vs-distance along line between them.

This turns one-off PNG sections (#6) and 2D classifier maps into ONE live tool: author picks map,
rotates, taps section where wants — and judges shape/classification by eye (same 052 doctrine:
author verifies WITH OWN EYES, no RMSE and no faith in agent).

## ⚠️ Hard author requirement: do NOT touch old viewer
`tools/viewer/viewer.html` + `viewer.js` (052) leave as is — "no extra tools". New
viewer — **separate** page (`tools/viewer/gallery.html` + `gallery.js`), reuses vendored
three.js (`tools/viewer/vendor/`), doesn't modify old. Classifier export — ADDITIVE field in
data (old viewer ignores it) OR separate sidecar, so old path stays byte-identical.

## Really "profile by two clicks"? — YES, standard for three.js
1. `THREE.Raycaster` from mouse click on surface-mesh → world point (x,y,z) of intersection. Two clicks → A and B.
2. Walk along A→B N steps; at each — take depth FROM ALREADY LOADED display-mesh (barycentric
   interpolation on triangle under point) — this is "reading surface", not new geometry.
3. Draw profile in 2D inset (canvas under scene): depth downward, like render_section.py.
4. Show line A–B and points on top of 3D.
Parity with production (as 052 did for section): C++ `section_profile`/`sampleDepth` at same A,B gives
**golden** profile; auto-test checks JS-profile against golden (JS must not "calculate its own").

## What we build (specification)
1. **Map picker.** Dropdown list / grid of map previews; selection loads that map's data to scene (without
   page reload). Source list — manifest (names + data paths), generated by export.
2. **3D scene per map** (reuse 052): OrbitControls (rotate/zoom), vertical exaggeration slider,
   auto-camera by bbox.
3. **Three layer-groups with checkboxes** (visibility independent):
   - **Source:** contours (color by level), soundings (points with depth), shore/walls (lines).
   - **TIN:** surface (naive z) + mesh edges; constrained/wall-edges own color (like 052).
   - **Classifier:** TIN faces COLORED by label (Channel=blue, Ridge=orange, Bank/Pit, Slope/Flat
     muted), uncertain — semi-transparent/hatched (like 2D map render_chart_map), Pit/Bank — marker points.
4. **Interactive profile by two clicks** (headline feature): "section" mode → click A, click B → inset-graph
   of profile + line in 3D; "clear" resets. (Opt.: series of parallel sections; export PNG section.)

## What to reuse (not invent)
- **ViewerData / `buildViewerData`** (052) — display-refined mesh + contours/soundings/walls/bbox. Extend
  ADDITIVE: classifier label and supported flag ON BASE FACE (each display-sub-triangle inherits
  label of its base face f — `appendFace` already knows f). Old viewer ignores new fields.
- **classifyAll + featureSupported** (#103) — labels and support already there; in census/mapdump counted. Same
  `makeSupport`/`featureSupported` (contour-bracket, or measurement density at <2 levels).
- **section_profile + sampleDepth** (#6) — C++ profile golden for parity test.
- **three.js (MIT)** — vendored in `tools/viewer/vendor/` (052), reuse.

## What to do
- **Export (C++).** New CLI, e.g. `leadline gallery-export <chart...> <outdir>` (or extend
  `viewer-export-chart`): per map — ViewerData (+ classifier-labels/supported as additive field) to
  `gallery/<cell>.js` (`window.LEADLINE_GALLERY_<cell> = {...}`) + common `manifest.js` (map list). Plus
  `section_golden` on pair of fixed points for profile parity test. Deterministic.
- **Gallery viewer (JS/HTML).** `tools/viewer/gallery.html` + `gallery.js` (separate from 052): picker, three
  layer-groups, face coloring by label, OrbitControls, vert. exaggeration. "Section" mode: raycast 2 points →
  barycentric sample along line → inset-profile + line/points in 3D.
- **Script/command.** `scripts/gallery.sh` (build → gallery-export by map list → http-server →
  open `gallery.html`); opt. slash `/gallery`. Reuse `serve.py`.
- **Tests.** (1) export: manifest non-empty, per-map fields aligned (labels parallel to tris, indices valid),
  determinism (byte-identical re-export). (2) **Profile parity:** JS-sample along A→B == C++
  `section_profile` golden (same A,B, same mesh) to int/double boundary (like section in 052).
- Record iterations in `TIMELOG.md`.

## Commit order (guideline, within per-commit limits)
1. Export: classifier-labels/supported as additive field in ViewerData + test alignment/determinism (old path byte-identical).
2. `gallery-export` CLI (multi-chart → `gallery/*.js` + `manifest.js`) + test manifest.
3. `gallery.html`/`gallery.js`: map picker + scene + OrbitControls + Source/TIN layer.
4. Classifier layer (face coloring by label + uncertain-hatch + Pit/Bank points).
5. **Interactive profile by 2 clicks** (raycast + barycentric sample + inset) + golden-parity test. → GATE.
6. (Opt.) series of sections / export PNG section.

## Acceptance (DoD)
- **Gate (author himself):** open `gallery.html`, pick map from list, rotate in 3D; toggle
  Source/TIN/Classifier layers and see difference; **tap two points — under scene builds vertical profile**
  along line, line visible in 3D; switch map — everything reloads.
- **Invariant tests:** export-fields aligned and valid; DETERMINISM; old `viewer-export` byte-identical;
  **parity** of JS-profile with C++ `section_profile` golden. (Project rule: feature doesn't exist without visible
  gate AND invariant test — here "author rotated + built section" + asserts for export/determinism/parity.)

## Public sources
- **three.js** — MIT (`Raycaster`, `OrbitControls`, `BufferGeometry`) — already vendored (052), in `THIRD_PARTY.md`.
- **Profile/sample** — reuse own `sampleDepth`/`section_profile` (#6) for golden; JS barycentric =
  surface reading, not new geometry.
- **Landform coloring** — same labels from classifyAll (#103, Wood 1996 / Peckham 2011), as in 2D map.

## Clean-room notes
- Pure visualization: JS only READS exported data and draws. Profile sample — barycentric on
  ALREADY computed C++ display-mesh; golden test catches if JS "calculated its own" (like section 052).
- do NOT touch old viewer (052). Classifier-fields — additive/sidecar, old path unchanged.
- TIN-only; truth — optional held-out background, NEVER input. Determinism: fixed order/k/step.

## §Self-check (before showing author)
Before "ready": does raycast really hit surface (not background) and two points give EXPECTED line?
Does JS-profile match golden `section_profile` (else section lies)? Classifier coloring in 3D matches
2D map render_chart_map on same map (else labels misaligned)? Does picker really reload data
(not show old map)? Does old `viewer.html` open as before (not broken by additive-field)? That page opened and drew something — NOT proof; check on 2–3 maps and verify section against C++.
