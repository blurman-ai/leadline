# 103 — Agent section probe: raw seabed slices on request for self-check of classification

- Stage: 4 / validate (probe)
- Module: VALIDATE / PROBE
- Complexity: medium
- Status: completed (the file recorded closure on 2026-07-02; backlog hygiene move 2026-12-09)
- Opened: 2026-06-25
- Start date: 2026-06-25
- Spun off from: 100 (inspection harness)
- Related: 100 (harness), 089 (classifier we're validating here)

## Goal (one phrase)

Tool that **on request returns RAW local seabed data around a point** (depth grid,
horizontal sections, normals, edge sharpness) so **agent himself, by eye with numbers, verifies
classification** — is it channel, bank, pit, junk, or label lies. **Agent = classifier. Program
delivers raw data and does NOT judge.**

## Frame (lesson from drift)

- Program **does NOT classify shape**. Cuts seabed where I say, returns raw numbers.
- Geomorph label (`classifyFace`/089) shown as **pipeline claim** for my verification — not probe verdict.
- 1-D auto-descriptor (`geometry_profile`/`classifyProfile` + detrend) in #103 **NOT used**: in
  D-design input no 1-D profiles, nothing to compute. Module `geometry_profile` stays alive
  **only for #100** (`descriptorCalibrationPasses` in `tools/geometry_inspection_export.cpp` + test).
- Don't merge with #100-harness — different goals (#100 = package for fresh reviewer-agent over pipeline;
  #103 = my own raw-eyes tool).

## State at 2026-06-25 (what's actually in code — verified + run)

**Done and committed** (`fdce240`, `d3e71f2`):
- `tools/inspect_at.cpp` rewritten from radial view to **D-probe** (~690 lines): at point delivers 4 layers
  of RAW DATA — **z-grid 10×10** (naive/geo/diff), **normals** (central differences, slope°/aspect° of both surfaces),
  **sections** (6 auto-levels: naive=`contourLevel` exact, geo=`sampleGeoField`41²+`extractContours`, mark
  match with source isobath), **edge sharpness** (`edgeDihedral`, kind free/contour/wall, sliver→`n/a`).
  Artifacts → `build/audit/<run-id>/probe/x<wx>_y<wy>/{grid,normals,edges,sections}.csv` + `meta.txt`;
  stdout — 2 grids (z_geo, diff) + summary (region/CLAIMED/component/z-range/worst-dihedral/edge counts).
- `src/validate/section_probe.{h,cpp}` — `probeRegion` (window `4·s`/`4·d` from data density — **relative,
  not made-up meters**) + `centralGradient`. `edgeDihedral` — wrapper from `surface_diag` (no duplicate).
- `tests/section_probe_test.cpp` — 6 cases; `tools/render_probe.py` — topdown gate.
- 089 label = **CLAIMED** (pipeline claim for verification), not verdict; `geometry_profile`/1-D descriptor in #103
  not pulled (lives only in #100).

**Verified by run (synthetic, `--run-id check`):** channel (566,500) — `mode=contour s=5m→side≈20m`,
CLAIMED=Channel, relief 2.28 m, 51 edges (33 sliver), diff deepens center (trough visible in raw data); wall
(770,360) — z-grid shows discontinuity `5.0↔0.0 m` (`max|geo−naive|≈4.98`), 2 edges `kind=wall` caught.

**Uncommitted in tree:** `corridor.{cpp,h}`, `feature_label.cpp` (classifier 089 fixes, outside probe),
`docs/refs/README.md`, this task.

**NOT done (before closing #103):** `--chart <ENC>` / `--feedback feedback.json` — real tile and click from
viewer (stage 6; input still hard-coded synthetic); real-data gate (only synthetic passed); completed-doc
(stage 8); `inspect_at.cpp` header comment on region **outdated** — code rule "has contours → `4·s`",
comment says "contour near (dist≤s) → 4·s".

## Design (locked 2026-06-25, dialog with author)

**Evolution of `tools/inspect_at.cpp`** (named "seed #103"): radial view replaced by
D-grid + sections + normals + edge sharpness.

**Input.** `--at-world X Y` | `--feedback feedback.json` (world click from viewer);
`--chart <path>` (real ENC, `readChart`→`buildMeshFromChart`) | without it — analytical seabed
(pattern `contour_density`); `--run-id <id>` (determinism, not clock).

**Region** (center = query point; variant C, 2026-06-25):
- `s` = local vertex step of nearest source isobath (length of nearest chart contour segment);
- `d` = distance to nearest source data (contour vertex **or** sounding; tiebreak by
  smallest index — determinism);
- **has contours** (norm for ENC): window side = `4·s`;
- **no contours at all** (pure-sounding map): side = `4·d`;
- **grid 10×10** nodes in window.
- *Log:* initial gate "contour closer than `s` to center → 4·s, else 4·d" almost always went to
  `4·d` (contour rarely within ~5 m) → window collapsed at single sounding (CH-y600: 4 m) and
  inflated in sparse zone (BANK-3: 179 m). Replaced with "has contours → always 4·s" — windows became
  9.7–25.8 m across all 12 features. (`d` remains for contour-free maps; kNN-fallback — if needed.)

**Output layers** (CSV/JSON in `build/audit/<run_id>/probe/<tag>/` + compact summary to stdout):
1. **z-grid** — `z_naive` (`sampleDepth`/`baryDepth`, P1) and `z_geomorph` (`geomorphDepthAt`) at each
   node + their `diff = geo − naive` ("what geomorphology added"). Off-mesh nodes → `n/a`.
2. **Horizontal sections** — ~6 auto-levels (patch z-range, equal steps). Naive — exact via
   `contourLevel(mesh.tin)`; geomorph — march on fine field subgrid (`TruthField`+`extractContours`,
   since geo is field, not piecewise-linear TIN). Levels matching real source isobath
   (`mesh.chart.contours[].level`) marked.
3. **Normals** — central differences over the 10×10 grid itself (both surfaces): raw gradient
   `dz/dx, dz/dy` + `slope°` + `aspect°` (compass). One method for both, normal from shown numbers.
4. **Edge sharpness** — `edgeDihedral` (exposed from `surface_diag.{h,cpp}`, not duplicated) on all
   patch edges: `kind(free|contour|wall)`, dihedral angle `geo°` and `naive°`, `n/a(sliver)` on needle.
   Free edge with large geo° at small naive° = wrinkle-artifact; angle on wall/contour is physical.

**Gate.** Topdown PNG of patch (Python from C++ dump): relief geo + isobath sections + quiver of normals +
edges in color by dihedral angle; overlay **geomorph label** (`classifyFace`) + panel of useful numbers
(`s`/`d`/side, z-range, `max|geo−naive|`, worst dihedral°, component: faces/touchesFrame/Wall/
oneFaceWide/elong, dist to frame/wall/contour). Run on real tile — "check on real data".

**Test invariant** (probe doesn't judge → test checks **correctness of delivery**, not correctness of class):
- *consistency*: grid node matching source vertex → `z_naive` == source depth **exactly**;
- *region sizing*: side = `4·s` at known contour step; fallback = `4·d`;
- *determinism*: same chart+point+run-id → **byte-for-byte** same files;
- *normals*: on analytical slope `slope°`/`aspect°` = analytical within tol;
- *sections*: level bracketed between source contours; levels in patch z-range.

## Stages (commit — only by author command)

1. ✓ `edgeDihedral` exposed from `surface_diag.h` (delegating wrapper, no duplicate).
2. ✓ `inspect_at`: region (s/d, 4×, 10×10) + z-grid naive/geo + diff → `grid.csv`.
3. ✓ normals — central differences over grid (`centralGradient`) + slope°/aspect° → `normals.csv`.
4. ✓ sections — naive exact (`contourLevel`), geo via `sampleGeoField`+`extractContours`, 6 auto-levels,
   mark match with source isobath → `sections.csv`.
5. ✓ edge sharpness — `edgeDihedral` on covered face edges, `kind` + geo°/naive° + dist → `edges.csv`.
6. ⏳ PARTIAL: `--run-id` exists; `--chart`/`--feedback` (real ENC, click from viewer) — NOT done
   (run goal was synthetic; add readChart→buildMeshFromChart as in headline_real).
7. ✓ Python topdown gate (`tools/render_probe.py`): relief geo + sections + quiver + edges in color +
   label overlay + number panel. Verified visually on pit/bank/channel/wall (synthetic). Run on
   REAL tile — after stage 6.
8. ⏳ TODO: rewrite in completed style after full completion (after 6 + real-data gate).

## Implemented — files (2026-06-25, committed `fdce240`/`d3e71f2`)

- `src/validate/surface_diag.{h,cpp}` — public `edgeDihedral(mesh,wf,h,minAngle)` (wrapper).
- `src/validate/section_probe.{h,cpp}` — `probeRegion` (region s/d, clean, testable) +
  `centralGradient`(`GridView`→`Grad2`).
- `tools/inspect_at.cpp` — rewritten from radial view to D-probe (4 layers + meta).
- `tools/render_probe.py` — topdown gate (plotting-only).
- `tests/section_probe_test.cpp` — 6 cases: region contour/fallback/neatline/determinism, normal on
  analytical slope, off-mesh→n/a. Full suite green (286 tests). Lint clean (clang-format/cppcheck/lizard).
- Test invariant *consistency* (node=source vertex → z_naive exact) — inherited from `baryDepth`
  (originals-exact), not duplicated as separate case in #103.

## Run on synthetic + skeptic-pass (2026-06-25)

Stages 1–2 implemented and built (Debug). Run on 12 points (3 pits / 3 banks / 4 channel / 2 wall).

**Data adequate** — probe correctly delivers RECONSTRUCTED surface:
- channel — elongated trough, and axis curvature (`520+120·sin(0.0055y)`) reproduced exactly in window;
- wall — discontinuity `max|geo−naive|≈5 m`, edge `kind=wall` caught;
- where feature captured by sparse chart — pit/shoal visible (PIT-1, BANK-2);
- where nearly lost (PIT-3) — slope honestly shown, label `Slope` matches data.

**Diagnostic label discrepancies (why #103 exists):**
- PIT-1 (250,260) marked `Channel` on round pit — suspicious;
- pits/banks in sparse zones often `Slope`; clear `Bank` caught only in BANK-2.

**Two real boundary cases of REGION-SIZING (author's decisions, not bugs — rule `4·d`/`4·s` implemented as agreed):**
1. **Collapse:** at single sounding `d→0` → tiny window (CH-y600: `d=1m` → side 4 m, feature invisible). `d` = distance to nearest data — poor density proxy when one point nearby.
2. **Inflation:** in very sparse zones `d` large → window ≫ features (BANK-3: `d=44.7m` → side 179 m, relief is background slope, not bank).
   → possible fixes (NOT applied without asking): floor/ceiling on side; take k-th nearest/average, not nearest; or side from `s` always, `d` only as clamp.

**Triangulation:** at BANK-1 all patch edges — slivers (smoothness immeasurable) — real sliver pathology of sparse zones (cf. sliver_*-tools).

## Do NOT do

- Do not turn program into shape classifier (slope-threshold tuning — wrong direction).
- Do not merge with #100-harness.
- Do not pull `geometry_profile`/1-D descriptor into #103 path.

## Conclusion from external analysis (2026-06-25)

Idea #103 fits right class of tools: **closed-loop geometry validation for agent-written
code**. Code/pipeline builds geometry, separate tool extracts verifiable facts, agent judges by
facts. This closer to CADSmith/IterCAD approaches than usual “generated code → looked at picture”.

Main principle keep rigid:
- program delivers measurements (`z`, `diff`, sections, normals, dihedral angles, component/meta);
- geomorph label — only `CLAIMED label`, pipeline claim 089;
- final classification “channel/bank/pit/wall/junk/label lies” remains with agent/author.

What to finish before closing #103:
- `--chart <path>`: real ENC (`readChart` → `buildMeshFromChart`) instead of only analytical seabed —
  **ALREADY DONE** (verified 2026-07-02): `tools/inspect_at.cpp:519-522` parses `--chart`, `buildMesh(args)`
  (`tools/inspect_at.cpp:1669-1676`) calls `buildMeshFromChart(readChart(args.chart))` when set. Not
  re-tested here beyond a `grep`/read confirmation — leaving this line as history, not deleting it.
- `--feedback feedback.json`: point from viewer click, so scenario is “saw suspicious → took raw probe”;
- real-data gate: at least one run on real tile with PNG and CSV, not just synthetic;
- sync comment in `tools/inspect_at.cpp` with actual region rule: **if contours exist
  at all → `side=4*s`; if no contours → `side=4*d`**;
- keep sliver/needle as separate quality signal: `edgeDihedral` on sliver honestly `n/a`, but fact itself
  “patch dominated by slivers” must be visible in summary/gate.

Risk not to fix blindly: absolute thresholds “already bank/channel/junk” turn #103 back into
classifier. If quality threshold needed, it should be either geometric sanity signal
(e.g., needle/sliver/min-angle), or printed as hint next to raw numbers, not as verdict.

## Closed 2026-07-02: the four remaining checklist items

1. **`--feedback <feedback.json>`.** `tools/viewer/serve.py` already persisted clicks (JSON-Lines, one
   `{"x","y","depth","note"}` object per line, world/grid coords — verified against `viewer.js:225-234`'s
   `pos()`/`pickPoint()` inverse math, same frame `--at-world` and `grid.csv` already use) — no server
   change needed. Added to `tools/inspect_at.cpp`: `lastFeedbackPoint` (:498, scans the last non-empty line
   for the `"x"`/`"y"` keys — not a general JSON parser, the producer's key order is fixed) wired into
   `parseArgs`'s new `--feedback` branch (:544-558), which just sets `a.wx/a.wy/a.ok` and falls through to
   the existing `--at-world` path. Combinable with `--chart`/`--run-id`. Missing/unreadable file: one-line
   stderr message + usage (exit 2), no crash. Verified: `--feedback` on a hand-built
   `{"x":4870.46,"y":6587.51,...}` against `enc_us5ny1cm_sub.chart` produced byte-identical `grid/edges/
   sections.csv` and `meta.txt` (path-string aside) to the equivalent `--at-world 4870.46 6587.51` call
   (`diff`, both directions clean); a 2-line feedback file confirmed "last entry wins".
2. **Real-data gate.** `gates/103_probe_real_ak3da.png` (`US4AK3DA`, wall-adjacent (30731,6435) — lands
   on-mesh, `touchesWall=y`, no relocation needed) and `gates/103_probe_real_ny.png`
   (`tests/fixtures/real/enc_us5ny1cm_sub.chart`, Ridge feature (4870.5,6587.5)). Regeneration commands and
   what each image shows: `gates/103_probe_real_GALLERY.md`.
3. **Region-rule comment.** Checked `tools/inspect_at.cpp:8-10` (header) and `src/validate/section_probe.h:
   49` — **already correct** as of commit `e1665b1` (`feat(103): probe surfaces corridor closure numbers
   behind the CLAIMED label`), which replaced the old "contour near (dist<=s)" wording with "any source
   contour present -> side=4*s; contour-free chart -> side=4*d" — matching `section_probe.cpp:80-94`'s
   actual `probeRegion` logic exactly (`r.contourMode = haveContour; r.charLen = contourMode ? sGrid :
   dGrid`). No discrepancy found; no code or comment change made here.
4. **Sliver visibility.** `tools/inspect_at.cpp`: `patchSliverCount` (:1285, reuses `triMinAngleDeg` and
   `kSliverMinAngle` — no second angle formula) counts faces of the probe patch (`Grids::faces`, the same
   face set `collectEdges` already uses) below the sliver threshold; wired in `runPointProbe` (:1745-1748)
   into new `Report::sliverFaces/patchFaces` fields; `sliverDominated()` (:683, majority i.e. >50%, the
   same style of threshold `probeTrust` already uses for a different quality axis) drives the console line
   `printSummary` (:768) `slivers: N/M faces (X%) in probe region [dominated]` and three new `meta.txt` keys
   (`sliver_faces`, `sliver_faces_total`, `sliver_dominated`, :792) which `tools/render_probe.py`'s
   `panel_text` now also shows. Explicitly a mesh-quality signal ("don't trust dihedral/curvature reads
   here"), not folded into CLAIMED or any shape decision. Hand-verified: a probe at
   `--at-world 1332 28682 --chart data/enc/US4AK3DA.chart` reported `13/15 faces (86.7%) [dominated]`;
   independently recomputed in Python from `--mapdump`'s `faces.csv` geometry for the exact same 15 face
   indices (captured via a temporary debug print, removed afterward) using the same Law-of-Cosines
   min-angle formula — exact match, 13/15.

All four verified together: `cmake --build build/debug && ctest --output-on-failure` — 314/314 tests green
(the parallel session's `feature_coherence`/`flood_classify` work was untouched). `clang-format-18 -i
tools/inspect_at.cpp` applied (repo's `scripts/lint.sh` scopes to `src/`+`tests/` only, so `tools/*.cpp`
isn't in its file set — formatted manually to CI's clang-format-18 instead). No new tests added: these are
plumbing/wiring items on an existing tool, not a new invariant or pipeline stage.

Materials / literature moved to common reference:
`docs/refs/README.md` → “Agent geometry validation / CAD-loop references (#100/#103)”.

## Geomorph step observability contract (added 2026-07-02, prep for #113/#115)

When geomorph point insertion becomes real (post-#113, needs #115 provenance), every insert/deform step
MUST emit an agent-readable before/after set — this is the agent-side analogue of "if it can't be seen,
it isn't done" (the author has /view; the agent has numbers, CSV and top-down PNG):
- (a) counters: points inserted/rejected, bracket violations (invariant: **0**), printed by the step itself;
- (b) `diffSnapshots` before→after: `movedSourceVertices = 0`, `createdVertices = N`, `maxZDelta`,
  locality box (the tool exists in `src/validate/geometry_snapshot` but today is only self-diff-smoked in
  `label_components_dump` — wire it into the real step);
- (c) `faces.csv` label map + `inspect_at` sections through the insertion region, before and after
  (`--run-id` pairs are diffable under `build/audit/`);
- (d) top-down phase PNG via `render_probe.py`.
Blocked today by: inserted points go into a throwaway `CdtInput` that feeds no surface (main.cpp
`upscalePhasesToProbe`, the 063/085 gap) and no vertex provenance (#115). This section is the missing
stage-6/8 shape of this task: the probe exists; the insertion loop must be REQUIRED to speak through it.

### Implemented 2026-07-02: `leadline upscale-audit <outdir> [--chart <file>]`

New CLI subcommand (`src/main.cpp` `cmdUpscaleAudit`, registered in `kCommands`) runs the SAME refine()
flow as `upscalePhasesToProbe` — shared `upscaleRefineParams()` (`src/validate/upscale_audit.h:19`, also
now used BY `upscalePhasesToProbe` at `src/main.cpp` so viewer and audit are provably one flow; verified
byte-identical `probe_scene.js` before/after this change, see below), instrumented via
`runUpscaleAudit`/`printUpscaleAuditReport`/`writeUpscaleAuditArtifacts` (`src/validate/upscale_audit.{h,cpp}`):

- **(a) counters** — `src/validate/upscale_audit.cpp` `printUpscaleAuditReport` prints `RefineStats`
  straight from the real `refine(tin, in, params)` call (`refine.h:45-53`; no separate counting logic —
  `bracketViolations` is `refine.cpp`'s own `inBracket` check at the moment of insertion, structurally 0
  by convex-barycentric-of-a-strictly-inside-point, not a post-hoc clamp).
- **(b) snapshot diff** — `runUpscaleAudit` (`upscale_audit.cpp:167-190`) captures `mesh.tin` before,
  `refine()`'s rebuilt TIN after, diffs via `geometry_snapshot::diffSnapshots` with `expected` = the
  bbox of the ORIGINAL vertices (Steiner centroids are structurally inside the hull of the originals, so
  `outsideLocality` is a real, non-trivial invariant, not a rubber stamp). `printUpscaleAuditReport`
  reuses `writeMeshDiff` verbatim (no duplicate printer).
- **(c) before/after artifacts** — `writeUpscaleAuditArtifacts` (`upscale_audit.cpp:214-239`) writes
  `<outdir>/{before,after}/faces.csv` (shared writer, see below) and `<outdir>/{before,after}/sections.csv`
  (naive/P1 `contourLevel` at the chart's own levels, clipped to the bbox of Steiner points, ±10%
  margin) + `<outdir>/steiner.csv` + `<outdir>/summary.txt`. "after" is a REAL re-triangulation of the
  refined `CdtInput` via `buildMeshFromCdtInput` (new function, `src/stage4.h`/`.cpp`, factored out of
  `buildMeshFromChart` — no hand-rolled TIN). Before/after sections DO differ (row count, not depth —
  see finding below); the CLI always prints an honest one-line caveat either way (`main.cpp`
  `printSectionsCaveat`).
- **(d) top-down PNG** — `tools/render_probe.py --upscale-audit <dir> [out.png]` (new `render_upscale_audit`
  + `draw_faces`/`draw_steiner`/`faces_bbox`/`audit_summary_text` helpers): before/after wireframe panels
  (same bbox, directly comparable) + Steiner points in red on "after" + the printed counters as a text
  panel. Gates: `gates/103_upscale_audit_synthetic.png`, `gates/103_upscale_audit_ak3da.png` (both
  gitignored per convention), described in `gates/103_upscale_GALLERY.md`.
- **shared writer (#110 dedup)** — `writeFacesCsv` moved out of `tools/inspect_at.cpp` (was
  file-local, called from its `--mapdump`) into `src/validate/faces_csv.{h,cpp}`, decoupled from any one
  classifier (`vector<string>` labels + `vector<bool>` supported, caller builds them). `inspect_at.cpp`'s
  `writeMapDump` now calls the shared writer; its own local `classifyAll`/`Support`/`featureSupported`
  duplicate of `geomorph/feature_support.h` (flagged in a pre-existing code comment as "separate cleanup")
  was left untouched — out of scope here, still a real dedup TODO.

**Finding surfaced by making the step speak (real bug, not a test artifact):** first synthetic run showed
`maxZDelta: 5` where 0 was expected. Root cause: `cdtInputFromChart(chart)` alone leaves wall nodes at
their stub-0 depth; the real depth comes from a separate `resolveWallNodeDepth` pass applied when
`mesh.tin` itself was built (see `buildMeshFromCdtInput`). `upscalePhasesToProbe`'s `CdtInput in =
cdtInputFromChart(mesh.chart)` has the exact same gap — invisible until now because its result was
thrown away (throwaway `CdtInput`, this section's own opening line). Fixed LOCALLY inside
`runUpscaleAudit` (`upscale_audit.cpp:173-178`, `baseInput.depth = mesh.tin.depth`) — deliberately NOT
touched in `upscalePhasesToProbe` itself, to keep `viewer-export`'s `probe_scene.js` byte-stable (verified:
diffed a build with vs. without the fix, identical). Left as a flagged follow-up, not fixed at the source,
since fixing it there changes production viewer output and needs its own review.

**Run numbers (2026-07-02, Debug build):**
| run | inserted | rejected | bracketViolations | movedSourceVertices | createdVertices | maxZDelta | before faces | after faces |
|---|---|---|---|---|---|---|---|---|
| synthetic (no `--chart`) | 600 | 0 | 0 | 0 | 600 | 0 | 3504 | 4669 |
| `--chart tests/fixtures/real/enc_us5ny1cm_sub.chart` | 600 | 0 | 0 | 0 | 600 | 0 | 239 | 1383 |
| `--chart data/enc/US4AK3DA.chart` | 600 | 0 | 0 | 0 | 600 | 0 | 7900 | 9054 |

All three hit `maxIterations=600` (the cap), i.e. more large-face candidates remained than the budget —
expected, matches the same cap `upscalePhasesToProbe` already uses in production.

**Test:** `tests/upscale_audit_test.cpp` (`upscale_audit_counters_and_diff_match`,
`upscale_audit_deterministic`) — in-process, asserts `bracketViolations==0`, `movedSourceVertices` empty,
`createdVertices.size() == inserted > 0`, `!outsideLocality`, and byte-for-byte determinism of counters
and Steiner points across two runs on the same mesh. Full suite green (307 tests incl. the 2 new ones).
`viewer-export` `probe_scene.js` confirmed byte-identical to a pre-change build (only touched
`upscalePhasesToProbe`'s params expression, not its values).

## Backlog hygiene disposition (2026-12-09)

Closed in `completed/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. The file already recorded “Closed 2026-07-02”; the probe and upscale-audit instrumentation were delivered, but the ticket never left `wip/`.
