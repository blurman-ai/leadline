# 085 — Debug-draw probe: pipeline draws itself via abstract sink + navigable viewer

> ✅ **DONE 2026-07-02 — visual gate accepted by author.** Shipped & committed (probe 9777c29/3273c6e,
> probe_json, `tools/viewer/probe.js`, `serve.py`): `src/debug/probe.{h,cpp}` (`Probe`/`NullProbe`/`SceneProbe`),
> `probe_scene.js` export, auto layer tree + stage slice + landmarks + `zoomToCursor`/fly-to + pick→`feedback.json`.
> Strong no-op invariant test green (pipeline byte-identical with/without probe). **This supersedes the
> "commits 4–6 NOT committed" progress note below — all landed.** Memory rule created: [[visualize-features-through-probe]].

- Stage: — (visualization/debug tool, outside stage-gate model; serves all stages)
- Module: DEBUG / GATES / export
- Complexity: hard
- Depends on: 052 (three.js viewer and `viewer-export` exist), 051 (data format)
- Blocks/serves: 063 (wrinkles — need inserted points + wireframe), 053 (geomorph umbrella),
  083 B/C/D (thalweg debug), and any future geomorph feature
- Status: wip
- Start date: 2026-06-23 (created 2026-06-23)

## Why (5 pains of current viewing, straight from author)
1. Every `/view` burns tokens on "building a new view" — each feature = manually editing
   `viewer_data.{h}` + `viewer_json.cpp` + `viewer.js` (as was the case with `z_thalweg`).
2. **Don't know where to look** — opened the scene, but where is the new feature — find it yourself.
3. **Can't see iterations and phases** — which stage added what is not visible.
4. **Inconvenient navigation** — hard to fly to the place you want to inspect.
5. **No points inserted by geomorph, and no its wireframe** — nothing to debug the wrinkle problem (063) with.

Root: viewer (052) knows about features **via hardcode** — fixed set of layers (`z_naive`/
`z_geo`/`z_thal`, contours, soundings, walls). Any new visualization requires touching three files.
Need a **generalized channel**: pipeline during generation "draws" primitives through an abstract sink
(like a logger), sink accumulates the whole scene per run and exports it in one piece; viewer shows what
arrived, layers are built automatically. Then debugging a new feature = a couple of `probe.addLine(...)`
calls in C++, without editing the viewer.

**This is NOT a replacement for 052, but a layer above it.** Base surfaces (naive/geomorph/section,
keeping parity with `contourLevel`) remain as-is. 085 adds a "probe-scene" alongside — arbitrary
annotations from code.

## Author's solutions (2026-06-23, via questions)
- **(Q1) Error feedback channel = pick in viewer → file.** Click on a point/face in 3D writes
  world coordinates + author note to `feedback.json`; agent reads the file and knows the exact location.
- **(Q2) "Phases" = pipeline stages.** Slice by stages `ingest→cdt→interpolate→geomorph` (etc.):
  each primitive tagged with its source stage; viewer filters by stage (checkboxes/timeline).
- **(Q3) Jump to location = named landmarks FROM CODE.** Pipeline marks places (channel mouth,
  bank #N, wall, "last change") → in viewer a "fly here" dropdown moves the camera.
  **Main case — real chart (New York, 068/070):** on a huge real chart with no landmarks
  "completely unclear where to look" (direct author quote). On the tiny analytic this goes unnoticed —
  debugging and gate approval must happen on REAL data (memory "verify-on-real-data"), that's where
  landmarks matter.
- **(Q4) Primitives:** base `surface / line / points / circle / rect` **+ arrows/vectors**
  (gradients, normals, thalweg direction) **+ text labels** (depth value, feature name,
  iteration number) **+ face highlighting** (fill triangle: flat pockets, sleeve faces,
  bracket violators).

## Architecture: sink as logger (DI, no-op by default)

Key design invariant (CLAUDE.md "Open/Closed", "logic in C++, plotting only"):
**instrumentation does NOT change pipeline output and does NOT become a hard dependency of the core.**

- **`src/debug/probe.h`** — pure-virtual `Probe` (NVI-style, like `Predicate`): set of
  `addPoints/addLine/addPolyline/addCircle/addRect/addArrow/addLabel/addFaces/addSurface`,
  each accepting attributes (`color`, `size`, `layer`, opt. `value`). Stages and geometry call probe
  **via injected reference**; core (`predicates`, `dcel`, `cdt`) does NOT know about probe —
  only stage wrappers and geomorph operators that have something to show.
- **`NullProbe`** — no-op implementation, default. With it the pipeline is byte-identical to "without probe".
- **`SceneProbe`** (`src/debug/probe.cpp`) — accumulates primitives in `DebugScene` (passive data carrier).
  Current stage/landmark set by scope (`probe.stage("geomorph")`, `probe.landmark("mouth", pt)`),
  so callers don't carry tags in every call.
- **`DebugScene`** — layers (name→primitives), stage on primitive, list of landmarks (name+camera/point).
- **`src/export/probe_json.{h,cpp}`** — serializes `DebugScene` to `probe_scene.js`
  (`window.LEADLINE_PROBE={…}`), alongside `viewer_data.js`. Deterministic.

Where NOT to place probe calls: inside exact-predicates and hot CDT loops (both YAGNI and risk of touching
determinism/perf). Probe — at stage boundaries and in geomorph operators, on demand.

### `probe_scene.js` contract (agree BEFORE code — keep flat)
```jsonc
{
  "bbox": [xmin,ymin,xmax,ymax,zmin,zmax],
  "stages": ["ingest","cdt","interpolate","geomorph"],   // order for timeline
  // IMPORTANT (contract update 2026-06-23): landmark = WORLD point of feature + coverage radius,
  // NOT cam/look. C++ does not know vexag(×8)/centering/pos() of scene — camera from C++ will fly off.
  // Viewer frames camera itself via its pos() from {at, radius}. (framing in JS, logic in C++).
  "landmarks": [ {"name":"channel mouth","at":[x,y,depth],"radius":120.0}, ... ],
  "layers": [
    { "name":"geomorph/inserted points", "stage":"geomorph", "kind":"points",
      "items":[ {"p":[x,y,z],"color":"#ffd24a","size":3,"label":"-12.4"} , ... ] },
    { "name":"geomorph/TIN wireframe", "stage":"geomorph", "kind":"line", "items":[...] },
    { "name":"skeleton/thalweg axis", "stage":"geomorph", "kind":"polyline", "items":[...] },
    { "name":"flat/pockets", "stage":"geomorph", "kind":"faces", "items":[ {"tri":[[..],[..],[..]],"color":"#3af","label":"pocket#3"} ] },
    { "name":"flow/gradient", "stage":"geomorph", "kind":"arrow", "items":[ {"from":[..],"to":[..],"color":"#fff"} ] }
  ]
}
```
Layer names `group/label` → viewer builds checkbox tree automatically (no hardcoded layers).
`kind` ∈ {points,line,polyline,circle,rect,arrow,label,faces,surface}.

## What to do (guidance; within per-commit limits — cut into sub-commits with review)
- **DEBUG** (`src/debug/probe.{h,cpp}`): `Probe`/`NullProbe`/`SceneProbe` + `DebugScene`. Stage/
  landmark — via scope objects. Minimal primitive set from Q4, **no premature generalizations**.
- **Injection**: `buildStage4Mesh`/geomorph operators accept `Probe&` (default `NullProbe`).
  First real consumer — geomorph: **refinement inserted points** + **TIN wireframe** (pain #5),
  skeleton axis (083), flat pocket highlighting (041/042), landmarks (mouth/banks/walls).
- **export** (`src/export/probe_json.{h,cpp}`) + CLI: `leadline viewer-export` additionally writes
  `probe_scene.js` (one run gives both surfaces 052 and probe-scene → fewer tokens/iterations, pain #1).
- **GATES/viewer** (`tools/viewer/viewer.js`+`.html`):
  - Auto layer tree from `layers` (pain #2: everything code drew, appears automatically in panel).
  - **Stage slice** (pain #3): checkboxes/timeline `stages`; primitive visible if its stage is active.
  - **"Fly here" dropdown** from `landmarks` — camera tween to landmark (pain #4, named locations).
  - **Convenient free navigation (pain #4, any location):** OrbitControls with `zoomToCursor`
    (scroll zooms toward cursor, not scene center); right-click/drag — pan;
    **double-click on surface → smooth camera tween to that point** (raycaster gives world
    point, orbit-target moves there). This makes flying to any location fast — no searching and no
    camera "flying off". On a large real chart (New York) this is the difference between "found the
    feature in a second" and "spinning endlessly".
  - Render all `kind` (points as discs — `discTexture` already exists; faces as semi-transparent fill;
    arrow as `ArrowHelper`; label as sprite text).
  - **Pick → `feedback.json`** (Q1): click catches nearest point/face (raycaster), prompt for note,
    POST to tiny `/feedback` endpoint of local server (`scripts/view.sh` → write to
    `tools/viewer/feedback.json`). Agent reads this file. (Without server — "copy JSON string" button
    as fallback.)
- **TESTS** (`tests/probe_test.cpp`):
  - **No-op invariant (main):** run with `NullProbe` vs `SceneProbe` → TIN/metrics **byte-identical**
    (instrumentation doesn't affect output — analog of archcheck "a rule without fixtures doesn't exist").
  - `SceneProbe` collects expected primitives (2-3 manual cases: added point with color/layer →
    it is in the right layer with those attributes).
  - **Determinism:** byte-identical `probe_scene.js` on re-export; fixed order of layers/primitives.
  - Primitive coordinates — world coords, originals exact (probe does not round).
- Record iterations in `TIMELOG.md`; decisions Q1-Q4 — in DECISIONS.md.

## Commit order (guidance)
1. `src/debug/probe.{h,cpp}`: `Probe`/`NullProbe`/`SceneProbe`/`DebugScene` + test (no-op invariant,
   attribute collection, determinism). No pipeline injection yet.
2. Inject `Probe&` into geomorph; first consumer: **inserted points + TIN wireframe** (pain #5).
3. `probe_json` export + CLI writes `probe_scene.js` + export determinism test.
4. Viewer: auto layer tree + render all `kind`. → probe layer visible.
5. Stage slice + landmarks dropdown (camera tween).
6. Pick → `feedback.json` (+ endpoint in `scripts/view.sh`). → **GATE** (author spins, jumps,
   clicks on error).

## Progress
- **2026-06-23 — contract agreed** (Probe API + `probe_scene.js`): see landmarks update above
  (point+radius, not cam/look). Author decision via /issue.
- **2026-06-23 — commit 1 ready (NOT committed, awaiting command):** `src/debug/probe.{h,cpp}` —
  `Probe` (NVI, abstract) / `NullProbe` (no-op) / `SceneProbe` / `DebugScene` + passive carriers
  (`Vec3`/`Kind`/`Attr`/`Primitive`/`Landmark`). Stage scope — RAII (`StageScope`). `tests/probe_test.cpp`:
  5 tests green (attribute+layer collection, restore+stage registration, no-op smoke, determinism,
  exact coordinates). Wired into CMake (`leadline_core` + `leadline_tests`).
  - **Scope decision (YAGNI):** commit 1 includes primitives with near-term consumers (geomorph):
    `points/line/polyline/arrow/faces/label`. **`circle/rect/surface` deferred** until first real
    consumer (CLAUDE.md: "second generalization layer only when second case requests it"). `kind` enum
    in contract kept complete.
  - **Honest about main test:** "no-op invariant" in STRONG form (pipeline byte-identical with and
    without probe) requires injection — that is **commit 2**. In commit 1 it is only smoke (NullProbe
    doesn't crash).
- **2026-06-23 — commit 2 ready (NOT committed):** injection of `Probe&` (default `nullProbe()`) into
  `buildViewerData` — the real site of refinement sub-points (where `zg` diverges from `zn`, wrinkles
  063 live). First consumer: layer `geomorph/inserted points` (non-corner sub-vertices, same `latticeVertex`
  that build the surface) + `geomorph/TIN wireframe` (**base CDT-TIN**, not refine sub-mesh — for debugging
  wrinkles the face grid + interior points matter; and 4.5× lighter in size) + landmark "deepest".
  `addSegments` (bulk segments) added by consumer. **Strong no-op test:** serialized viewer_data
  byte-identical Null vs Scene. +layer test. All 228 tests green.
- **2026-06-23 — commit 3 ready (NOT committed):** `src/export/probe_json.{h,cpp}` → `probe_scene.js`
  (`window.LEADLINE_PROBE`), layers grouped by name (order of appearance), uniform `{kind,pts,color,
  size,label}` per primitive (flatter than per-kind items draft). CLI `viewer-export` writes `probe_scene.js`
  via `SceneProbe`. Re-export determinism test + contract key test. Verified on real export:
  1.3 MB, 42360 inserted points (12/face × 3530), wireframe 5339 edges, landmark at (450,1000,31.4).
- **2026-06-23 — commits 4–6 ready (JS, NOT committed, AWAITING AUTHOR GATE):**
  `tools/viewer/probe.js` (separate module, additive to viewer.js): auto layer tree from `layers`
  (group/label), render all `kind` (points/line/polyline/arrow/faces/label), stage slice
  (checkboxes `stages`), landmarks dropdown → camera tween, `zoomToCursor`, double-click → fly-to,
  Shift+click → `feedback.json`. `tools/viewer/serve.py` (static + POST `/feedback`) replaced
  `http.server` in `scripts/view.sh`. JS — `node --check` OK; endpoint tested end-to-end
  (POST→200, write with non-ASCII). `feedback.json`/`probe_scene.js` in .gitignore.
  **BUT: visual gate NOT passed — only author can do it (`/view`).** JS not verified by eye.
- **Remaining:** (1) author spins `/view` — gate (checklist below); (2) on acceptance — memory rule (DoD).

## Acceptance (DoD)
- **Gate (= interactive `/view`, see memory "gate = 3D viewer"):** open scene — see geomorph inserted
  points and its wireframe; layer panel assembled automatically from what code drew; can slice by stage;
  landmarks dropdown flies to mouth/bank/wall; click on point — coordinates+note land in `feedback.json`,
  agent reads it.
- **Invariant tests:** (a) **no-op:** pipeline output byte-identical with and without probe; (b) `SceneProbe`
  places primitives in correct layers with correct attributes; (c) export determinism; (d) coordinates
  are world coords, originals exact.
- (Project rule: feature does not exist without visible gate AND invariant test.)
- **Create memory rule (required on completion):** memory file (`type: feedback`) saying that EVERY
  subsequent feature task **visualizes its work through probe** — adds its layer (inserted points/lines/
  highlighting), tags the stage and sets a landmark at the feature location; feature gate is reviewed
  through this channel. Link to `[[gate-is-3d-viewer]]`. This turns probe from "yet another tool" into
  a mandatory part of the working rhythm "feature not done until it's visible".

## Self-check (before showing author)
- Does probe really **not move** the output? Run numeric regression (RMSE/bracket) with and without probe —
  must match bit-for-bit, otherwise instrumentation leaks into geometry (forbidden).
- Inserted points/wireframe — are they the **same** refinement sub-points that build the surface, not some
  other set (otherwise wrinkle debugging 063 lies)?
- Do code landmarks steer camera to the **real** feature location (not bbox center)?
- Does `feedback.json` write world coordinates matching where author clicked (raycaster ↔ world)?

## Public sources / clean-room
- Pure instrumentation+visualization: probe only **reports** what has already been computed, doesn't
  touch geometry; JS only draws what arrives. If probe starts "solving" output math — violation
  ("logic in C++"). Safe for clean-room (even open source).
- three.js (MIT, already vendored 052): `ArrowHelper`, sprite text, `Raycaster` for pick.
- Local feedback endpoint — own minimal handler in `scripts/view.sh` (extend python http.server),
  no third-party dependencies.

## Notes on scope (important — this is "generalized engine", YAGNI risk)
CLAUDE.md explicitly warns against premature abstractions and "speculative engines". Here the author
**explicitly requested** abstraction — but keep it **minimal**: only Q4 primitives, only stages as tags,
only actually used consumers (geomorph). No plugin systems, style schemas, generalized "scene graphs".
Second generalization layer only when second real case requests it.
