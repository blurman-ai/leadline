# 171 — Confidence travels with every depth-bearing output (BRIEF §0.5)

- Stage: 4
- Module: GEOMORPH / EXPORT / CONTOUR
- Complexity: medium — geomorph/confidence.{h,cpp}, densify .iso writer, export/probe_json, viewer surface material
- Depends on: #162
- Blocks: #172, #173, #180
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: src/geomorph/confidence.*, src/densify.cpp (.iso v2 body), src/export/probe_json.cpp, tools/viewer/viewer.js (material)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
The product's own outputs carry confidence: per-vertex confidence on the exported surface, per-segment confidence on synthetic isobaths, and a visible encoding (transparency/hatching) wherever depth is drawn.

## Why (evidence)
BRIEF §0.5 makes uncertainty a built-in property of every depth-bearing output. Today confidence exists as a grid written by the `stage4` demo command (`confidence.grid`) and as viewer layers on the analytic scene; `leadline densify`'s `.iso` has no confidence at all, so the shipped artifact asserts depths with no trust measure.

## Scope
- Confidence evaluated on the product TIN (not a grid) for whichever surface #161 builds.
- `.iso` v2: per-segment mean/min confidence column; reader stays backward-compatible.
- Scene export: per-vertex `confidence` attribute; viewer encodes it (opacity + hatching below a threshold).
- Document the confidence model in GLOSSARY (inputs: distance to constraint, strip width, morphology ambiguity).

## Definition of Done
- [x] Test: confidence is 1 at original vertices, monotone non-increasing with distance in a synthetic strip.
- [x] Gate image: same chart with and without confidence encoding.

## Rules
Work in branch `t/171-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.


---

## How it works

`src/geomorph/confidence.{h,cpp}` now owns the product `ConfidenceField`. It is evaluated at points of
the product TIN, never on a raster. Distances are measured in world metres to original chart evidence:
constraint segments plus original chart vertices. Inserted Steiner/free vertices are deliberately not
evidence, so a dense mesh cannot make its own inserted nodes look authoritative merely because they are
nearby. Original vertices return confidence exactly 1.

The field uses the documented composition `C = exp(-(1+a) · (d/s)^2)`, with harmonic scale
`s = w·wRef/(w+wRef)`. `d` is distance to original chart geometry, `w` is the local width of the
bracketing contour strip, `wRef` is the chart-wide median strip width (or a density fallback on
sounding-only input), and `a` is morphology/bracket ambiguity as defined in `GLOSSARY.md` (directional disagreement
between the nearest points on the two bracketing rungs, plus mixed/outside-bracket penalties). The exact
form remains a project engineering composition under DECISIONS stop-flag 031; it is not claimed as a
validated geodetic uncertainty law.

`buildSurface` attaches confidence to extracted isobath segments after whichever #161 registry surface
was built. `IsoSeg` therefore carries explicit `meanConfidence`, `minConfidence`, and `hasConfidence`
state. The CLI writer emits ISO2: the original four geometry columns plus mean/min confidence. The
writer rejects unlabelled segments instead of silently inventing confidence 1. The mean/min are a fixed
five-sample deterministic summary along the segment, documented rather than represented as exact analytic
integration.

Scene surfaces carry per-vertex confidence in `debug::Surface::confidence`. `probe_json` serializes it
as `_CONFIDENCE`, the uppercase wire contract introduced by #179; older scenes without the field remain
valid and are treated by the viewer as display confidence 1. The live tension worker fills both
`tension/live` and the naive comparison surface, the strip scene fills the product strip TIN, and legacy
analytic probe surfaces forward their existing TIN-sampled confidence. The naive comparison surface has
only original vertices, so its vertex array is all 1; that is an inherent limitation of vertex attributes
on a coarse control mesh, not a hidden fallback.

`tools/viewer/viewer.js` renders surface confidence with a display-only shader: alpha decreases with
confidence and a screen-space hatch overlay appears near/below the #179 low-confidence threshold. The
checkbox “confidence opacity + hatching” disables the encoding without changing geometry, depth colours,
wireframe, slicing, or live recompute. Hatching is advisory display, not metric scale.

## What controls it

- Surface selection still comes from #161 (`--surface naive|canonical|strip|tension`, default
  `canonical`); confidence is attached after that selection, so no method has a separate confidence path.
- `.iso` output from `leadline densify` is now ISO2. The old v1 writer remains available internally as
  `writeIso` for byte-compatibility tests and lab users; product CLI output uses `writeIsoV2`.
- Python plotting readers in `tools/render_stage3.py` and `tools/render_synthetic_sections.py` accept
  both ISO v1 and ISO2. `read_iso(..., with_confidence=True)` exposes the extra columns when needed.
- The viewer checkbox “confidence opacity + hatching” toggles only the visual encoding. Scenes that omit
  `_CONFIDENCE` remain backward-compatible and display as confidence 1.

## What it connects to

- `src/densify.cpp` / `src/main.cpp`: product `.iso` generation and ISO2 bytes.
- `src/export/probe_json.cpp`: scene serialization shared by file export and live recompute.
- `src/export/tension_recompute.cpp`: live tension/naive scene surfaces.
- `src/export/viewer_data.cpp`: strip product scene and legacy probe-surface forwarding.
- `tools/viewer/viewer.js`: interactive display of `_CONFIDENCE`.
- #172/#173/#180 can now consume confidence from the product artifacts instead of reconstructing trust
  downstream. Routing must still treat the field as advisory uncertainty, not as proof of safety.

## Diagnostics

- `product_confidence_originals_one_and_strip_monotone` in `tests/confidence_test.cpp`: all original
  vertices in a synthetic nested-contour strip return exactly 1; samples moving from the 20 m source
  contour toward the strip centre are positive, below 1, and monotone non-increasing.
- `iso_v2_confidence_columns_and_missing_rejected` in `tests/densify_test.cpp`: ISO2 writes the two
  confidence columns and rejects a segment whose confidence state is missing.
- `probe_json_serializes_vertex_confidence` in `tests/probe_test.cpp`: scene JSON contains
  `_CONFIDENCE` aligned with vertices.
- Real-chart smoke on `tests/fixtures/real/enc_us5ny1cm_sub.chart` with canonical surface
  (`interval=2`, `maxDepth=30`) wrote ISO2, 7 levels / 121 segments, nodes `127->211`, invariants
  `dangling_interior_ends=0 isobath_on_land=0`. Confidence distribution across written segments was
  mean column min/max `0.1436/0.9997`; 53 of 121 segment means were below 0.9 and 2 below 0.55.
- Live scene smoke (`tension_viewer_recompute` on the same real chart, reduced tension iteration/cap
  settings) emitted `_CONFIDENCE` for `tension/live` (`314` values, range `0.1959..1`) and
  `naive/base` (`127` values, all 1 because every naive vertex is original).
- Gate image: `gates/171_confidence_encoding.png` (gitignored, not committed). It shows the same real
  chart and ISO2 isobaths side by side without and with confidence opacity + hatching.
- `node --check tools/viewer/viewer.js` passes. Python parser changes compile with `py_compile`.
