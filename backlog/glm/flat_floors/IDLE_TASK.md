# Overnight Task — Flat Floors & Sunken Depths: fix the product, prove it, show it in the viewer

Autonomous idle run of 2026-12-09/10. No questions to the author until the end of the run: every
permission is already in this session, and every missing fact is in the repository files.

## 0. Where you work

- Worktree `/home/localadm/projects/leadline_glm_night_floors`, branch `glm/night-flat-floors`, base
  `origin/master` `0d83efb`. This is the only tree you edit. Never touch the main clone
  (`/home/localadm/projects/leadline`) or any other `leadline-*` worktree.
- `data/enc` is a symlink to the main clone's ENC data: 24 raw `.000` cells and the legacy `.chart`
  files in `data/enc/crossband/`.
- Builds were started during preparation: `build/debug` (all targets) and `build/release`. Check both
  and finish them if needed (`cmake --build <dir> -j6`).
- S-57 conversion Python: `/tmp/leadline-s57-venv/bin/python` (pyogrio, geopandas). Plotting: system
  `python3` (numpy, matplotlib). Lint: `/usr/bin/clang-format-18`, `cppcheck`, `lizard`.
- Launcher: copy `backlog/glm/channel_study/run_capped.sh` into this directory and change its `RUNS`
  path. Every heavy binary (bench, probes, exporter, `ctest`) runs through it and nothing else.
- Read first: `AGENTS.md`, `docs/RESEARCH_LOOP.md`, `backlog/glm/derivative_height_contract/REPORT.md`,
  `docs/SURFACE_IDENTITY_AUDIT.md`, `docs/VIEWER.md`.

## 1. Why this run exists (author's finding, 2026-12-09)

The author opened the deployed viewer `http://<viewer-host>/leadline-6826254c/viewer.html` (static
scene from `leadline viewer-export`) and saw, in the channel, a flat bottom and sunken depths.

Measured on the deployed scene, transect `y = 347`:

| x, m | truth | naive | strip-tin | geomorph | thalweg |
|---|---:|---:|---:|---:|---:|
| 250 | 9.26 | 10.00 | 9.76 | 10.00 | 10.00 |
| 350 | 9.26 | 9.99 | 9.44 | 9.99 | 9.99 |
| 450 | 9.16 | 10.00 | 9.64 | 10.00 | 10.00 |
| 550 | 10.04 | 10.00 | 10.00 | 10.00 | 10.00 |

All four surfaces also hold a terrace at exactly 15.00 m for `x = 600..670`. At landmark
`thalweg #2` (451.7, 147.0) truth is 6.77 m, `surface/thalweg` 13.86 m, `naive` 10.00 m; at
`thalweg #4` (558.3, 758.1) truth is 14.25 m, `surface/thalweg` 19.08 m. The scene has 28 soundings,
contour levels 5/10/15/20, and only four lab surfaces: `naive`, `strip-tin`, `geomorph`, `thalweg`.
The registry product surfaces (`canonical`, `tension`) are absent from it.

**Author's rule: no flat floors between isobaths.** No artificial shelf sitting exactly at an isobath
level, and no pit deeper than the chart evidence allows. A flat that the evidence itself declares
(dredged area, a DEPARE that says flat) is not a defect. In this synthetic scene the true channel
bottom is itself nearly flat (about 9.2 m), so the check is "flat at the rung level or depth without
evidence", not "no flats at all".

## 2. Deliverables, in priority order (commit after each one)

1. **Product on the viewer scene.** Build `canonical` and `tension` through the registry
   (`buildSurface`, the pattern in `tools/headline_stage4.cpp` and
   `backlog/glm/derivative_height_contract/blind_pit_probe.cpp`) on the same analytic scene
   (`sampleSeabed(SeabedParams{})`). Run the transects above against truth. State plainly whether the
   10 m and 15 m shelves and the sunken depths are gone under the product.
2. **Instrument: flat-floor census.** A C++ tool (or an extension of an existing one) that, for one
   chart and one surface, measures artificial shelves (flat at an isobath level inside a strip) and
   unsupported pits, separates evidence-declared flats, and prints the worst places with coordinates.
   Python only draws. It must reproduce the known cases: blind-pit fixture `naive 31/31`,
   `canonical 0/31` shelf samples; the scene numbers in section 1.
3. **Viewer shows the product.** The static scene emits a registry-built `surface/canonical` and
   `surface/tension` with their isobaths; lab surfaces are labelled `(lab)`; the product surface is on
   by default. This is slices 2 and 3 of `docs/SURFACE_IDENTITY_AUDIT.md` (legacy viewer only). The
   web product (`web/`, gateway, client) stays frozen and untouched.
4. **Fix the product.** Wherever `canonical` still shows an artificial shelf or pit: find the cause
   first (suspect our own implementation, instrument the place, look with the existing eyes), then fix
   it in the product path with a unit test per fix. `canonical` remains the registry default; no flip
   to `tension`; no new parallel method; the old behaviour stays reachable by a flag for comparison.
   Real charts for the census: the 7 corpus coarse charts plus channel charts
   `tests/fixtures/real/enc_us5ny1cm_sub.chart`, `data/enc/crossband/trench_80.chart`,
   `US5BALAD`, `US5BALAE`, `US5BALAF`.
5. **Guard after any product change.** Frozen corpus, 17 pairs (`corpus/tune.txt`,
   `corpus/holdout.txt`), harness pattern `corpus_191_controls.sh`: `canonical` must not be worse
   than its pre-change shape or guard numbers. Invariants stay 0 (originals, bracket, dangling interior
   ends, isobath on land). Debug `ctest` green, scoped lint green.
6. **Deploy** (author's decision 2026-12-09: "<ssh-host-alias> yes"). Host `<ssh-host-alias>` in ssh config
   (`<ssh-host-alias>`, nginx). Live scene: `<webroot>/leadline-6826254c`; a sibling
   `leadline-bed9a07a` exists. Deploy only after 3 is verified, and, if the product changed, after 5 is
   green. Order on the host: copy the live directory to a dated backup; put the new files in a new
   sibling directory; replace the files in `leadline-6826254c` so the author's URL shows the fix;
   confirm with `curl` that the served `probe_scene.js` contains `surface/canonical`. Touch nothing
   else on that machine. Report both URLs and the backup path.
7. **Report** `backlog/glm/flat_floors/REPORT.md`: before/after tables and crops, the census per
   chart, the corpus guard lines, what was fixed and what was not with the reason, and proposed
   wording for a DECISIONS entry.

**Background job, start early with `JOBS=2`:** typed-input re-baseline of the corpus. Convert the 24
cells with the current typed converter
(`OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" /tmp/leadline-s57-venv/bin/python tools/enc_to_chart.py data/enc/crossband/CELL.000 data-local/crossband_typed/CELL.chart`),
run `crossing_audit` on the 7 coarse charts, then 17 pairs x 6 variants with the frozen summarizer.
Noise floor: 5 plain runs against 2 `setarch -R` runs on the US3EC08M and JP34NC8G cells. Mark every
verdict that falls inside the noise.

## 3. Rules

- **Git:** local commits on `glm/night-flat-floors` only; this file is the explicit command to commit.
  No push, no PR, no merge.
- **Do not edit** `DECISIONS.md`, `STATUS.md`, `JOURNEY.md`, `TIMELOG.md` or any ticket file: propose
  the text in the report.
- **Caps:** every heavy run through the launcher (`ulimit -v`, `timeout`, `setarch -R`): 2 GB for
  `leadline_tests`/`ctest`, 4 GB for everything else, at most 2 jobs at once. Never run uncapped; the
  previous overnight run was OOM-killed twice.
- **Scope:** no downloads; no web product work; no default flip and no promotion of `tension`.
- **Bugs** met on the way (measurement, data prep, crashes) are fixed with tests and noted.
- **Time:** about 8 hours. If behind, deliverables 1, 2, 3 and 6 are the minimum. Never deploy a
  changed product without the green guard; if the fix is not proven, deploy the viewer with the
  unchanged product and say so in the report.
- Repository files in English; the final report in chat in Russian. Look at every image yourself as a
  critical hydrographer before calling anything clean.
