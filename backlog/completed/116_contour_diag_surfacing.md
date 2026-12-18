# 116 — Surface contour angle/junction/levelfit diagnostics into probe/gate

> **Closed 2026-12-18 as superseded: the contour shape diagnostics it wanted surfaced are now the `iso_quality` measurers (#198, #199, #207).**

- Stage: 3-4 boundary (contour generation diagnostics) — export/viewer
- Module: contour / export / viewer
- Complexity: small-medium
- Depends on: fe0960b (viewer raw-isobath layer + contour angle/level diagnostics), 086 (thin synthetic scene isobaths)
- Related: 085 (probe viewer), 086
- Start date: 2026-07-02

## Status

NEW. Written from a 2026-07-02 audit: commit fe0960b added real contour diagnostics but they
only reach a hand-run console binary, against the AGENTS.md rule that a diagnostic needed to
understand behavior belongs in the tool/probe itself, visible to both agent and author, not a
throwaway.

## Problem (what is wrong now)

`tools/contour_density.cpp` has three report functions from fe0960b:
- `reportAngles` (`tools/contour_density.cpp:78`) — per-level sharpest-turn-angle stats.
- `reportJunctions` (`tools/contour_density.cpp:115`) — contour self/cross-junction points.
- `reportLevelFit` (`tools/contour_density.cpp:146`) — how well a level's polyline fits its
  source samples.

All three currently only `printf` to the console of a hand-run binary (called from `main` at
`tools/contour_density.cpp:205-209` for the analytic demo). None of this reaches:
- the viewer (`/view` — no layer, no landmark),
- the gallery,
- the pipeline console output during a normal `viewer-export`/`viewer-export-chart` run,
- or a gate image.

This is exactly the failure mode the AGENTS.md "diagnostics into base code" rule targets: the
signal exists, was worth computing, and is invisible to anyone not re-running
`contour_density` by hand.

Note: a synthetic-only guard for `reportLevelFit` in chart mode is being fixed separately today
(a different, narrower fix) — **do not fold that fix into this task**; this task is purely
about surfacing the existing diagnostics, not correcting `reportLevelFit`'s applicability.

## Plan sketch

- Emit worst-turn vertices (from `reportAngles`'s underlying per-vertex angle computation) and
  junction points (from `reportJunctions`) as a probe layer — e.g. `diag/contour-sharp-turns` —
  from the export path (`cmdViewerExport`/`cmdViewerExportChart` in `src/main.cpp`), following
  the existing pattern of layer-per-diagnostic already used for other probe layers (see
  `emitRawContours`, `emitUpscaleScene` calls in `cmdViewerExport`).
- Add one summary line to the export console output (sharpest turn per level, e.g. "L=10m:
  sharpest turn 142deg at (x,y)") printed by `cmdViewerExport`/`cmdViewerExportChart` itself, not
  buried in a separate tool run.
- Keep `contour_density` as the detailed console tool for deep-dive numbers — this task doesn't
  remove or replace it, only makes the headline signal reachable without running it.

### Fold-in: verify-then-remove the `writeViewerJs` / `LEADLINE_VIEWER_DATA` export path

Audited 2026-07-02 and confirmed dead in production:
- `writeViewerJs` (declared `src/export/viewer_json.h:15`, defined
  `src/export/viewer_json.cpp:158`) is called only from `tests/viewer_json_test.cpp` and
  `tests/probe_test.cpp` — both tests, not product code. **Note:** `viewer_json.h` also declares
  `writeSectionGolden` (`viewer_json.h:20`), which IS alive in production (`src/main.cpp` calls
  it from both `cmdViewerExport` and `cmdViewerExportChart`) — the dead code is `writeViewerJs`
  specifically, not the whole `viewer_json.{h,cpp}` translation unit. Any removal must split the
  two functions apart, not delete the file wholesale.
- `src/main.cpp` builds `ViewerData` objects (`buildViewerData`, used by `cmdVtkExport`,
  `cmdViewerExport`, `cmdViewerExportChart`) but every production caller feeds that data into
  `writeVtkBundle`, `writeSectionGolden`, or `writeProbeJs` — never `writeViewerJs`. The probe
  path (`writeProbeJs` → `probe_scene.js`) is what `tools/viewer/viewer.html` actually loads
  (`<script src="probe_scene.js">`); `docs/VIEWER.md` has zero mentions of `viewer_data.js`,
  `steps_data.js`, or `insert_data.js`.
- Stale generated artifacts consistent with an abandoned path sit in `tools/viewer/`:
  `viewer_data.js` (~8.7MB), `steps_data.js` (~12MB), `insert_data.js` (~3.5MB), plus
  `steps.js`/`steps.html` and `insert.js`/`insert.html` which load them. These are the only
  referrers of the three data files (confirmed by grep across `tools/viewer/*.html`,
  `tools/viewer/*.js`).
- The missing stage-slice filter noted in `tools/viewer/viewer.js:149` ("no stage filter — layers
  controlled directly") is already tracked under open #085 — this task references it, does not
  duplicate it, and does not fix it.

Verify no other consumer exists (grep repo-wide for `viewer_data.js`, `steps_data.js`,
`insert_data.js`, `writeViewerJs`, `LEADLINE_VIEWER_DATA` beyond the test files and the
`tools/viewer/*.js`/`*.html` pair already found), then either remove `writeViewerJs` from
`src/export/viewer_json.{h,cpp}` (keeping `writeSectionGolden` in place — it is live) +
`tests/viewer_json_test.cpp` + the probe_test.cpp coverage of `writeViewerJs` + the four stale
generated files + `steps.js`/`steps.html`/`insert.js`/`insert.html`, or, if a still-live reason
to keep the path turns up during verification, record that reason in `DECISIONS.md` instead of
removing it.

## Acceptance (DoD)

- `diag/contour-sharp-turns` layer visible in `/view` on both the synthetic demo and a real
  chart fixture (toggle-able, following the existing layer checkbox convention in
  `tools/viewer/viewer.js`).
- Export console output (`viewer-export` and `viewer-export-chart` runs) prints one
  sharpest-turn-per-level summary line — visible by running the binary, no extra flag needed.
- Dead-path decision recorded: either the `writeViewerJs`/`LEADLINE_VIEWER_DATA` path and its
  stale artifacts are removed (commit diffstat shows the deletions), or a `DECISIONS.md` entry
  states why it stays.
- `ctest --output-on-failure` green (accounting for `viewer_json_test.cpp` either being removed
  alongside the path or continuing to pass).

## Self-check (before showing author)

If the removal branch is taken: after deleting `writeViewerJs` and its test coverage, does the
build still produce a working `/view` (probe path untouched, `writeSectionGolden` still
compiling and still called from `src/main.cpp`) and does `viewer-export` still build clean?
Confirm `writeSectionGolden` was not accidentally touched — it is a different function in the
same file and is genuinely live.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current, no #117 interaction.
CHECK SOUNDING: /view raw-isobath layer + render_probe panel showing the same angle/junction/levelfit numbers
the C++ diagnostics print (single source, plotting only draws).
