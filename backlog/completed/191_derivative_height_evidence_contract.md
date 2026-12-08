# 191 — Rebuild the Stage-4 product surface on derivative-aware spline heights

- Stage: 4
- Module: INTERPOLATE / VALIDATE
- Complexity: hard — product architecture, spline/slope height solve, wall-depth contract, regression + corpus evidence
- Depends on: #161, #171
- Blocks: #172 re-run/author verdict, #170 re-decision, #173, #174
- Wave: corrective Stage-4 rewrite; run before any downstream Stage-4/5 work
- Touches: src/interpolate/, src/densify.{h,cpp}, src/validate/, tests/, tools/crossband_bench.cpp, tools/headline_stage4.cpp, backlog/glm/derivative_height_contract/ (new evidence), DECISIONS.md
- Executor: agent implementation + evidence; author reviews the new Stage-4 gate before closure/default claims
- Filed: 2026-12-08 (author stopped forensic analysis and ordered the derivative-aware rewrite)

## Goal
Rebuild the Stage-4 product surface so inserted/free vertices receive heights from explicit derivative-aware geomorphological evidence — slope direction, normals/gradients/tangents/curvature, and/or a cited spline built from them — rather than silently inheriting coplanar P1 planes. The existing spline/gradient/census work must become part of the product height decision, not remain quarantined as display or validation machinery.

## Why (evidence)
Git archaeology on 2026-12-08 showed that least-squares gradients, edge-Hermite/Nielson, Clough–Tocher, Hörmann strip profiles, and tensioned continuous-curvature splines exist in the project, but the canonical insertion path drifted into mostly coplanar P1 resolution scaffolding. The GR3CFQQK shelf/pit artifact made that visible: the product can increase mesh resolution without actually changing surface shape. The author decided not to spend more time isolating the old defect forensically; the corrective action is to rebuild Stage 4 around the intended derivative-aware mechanism and redo the affected evidence.


## Mandatory first gate — blind-pit synthetic fixture before any broad rewrite/corpus

Use the existing verification seabed line as the shortest controlled experiment, but add a **blind-pit variant**:
the Gaussian pit remains in hidden truth and produces its closed 10 m contour ring, while no cartographic sounding
inside the pit footprint is present in the chart. The current fixture deliberately adds a bottom sounding; the new
variant must omit it without disturbing the existing recoverable fixture.

Why this is the right first gate:

- the input evidence is realistic and minimal: a closed 10 m ring in an otherwise sloping seabed;
- the interior is underdetermined in exact depth but not qualitatively ambiguous: crossing the ring inward should
  continue downward, not become an artificial flat 10 m shelf;
- hidden truth is analytic and exact, so naive/product/new-surface error can be measured without waiting for a
  corpus;
- the failure mode is the same shape as the GR3CFQQK author complaint, but small, deterministic, and cheap.

Implementation order is mandatory:

1. Build the blind-pit fixture and export a focused cross-section/rows through rim → interior → opposite rim.
2. Measure the current naive/canonical baseline and show the artificial shelf/plateau honestly.
3. Implement the derivative-aware height mechanism against this fixture first.
4. Only after the fixture passes, run larger GR3CFQQK/corpus evidence. Do not start with a full corpus run.

Minimum acceptance shape for the fixture (calibrate exact constants from the analytic truth, but do not weaken the
qualitative requirements):

- the chart contains no cartographic sounding inside the pit footprint;
- naive or old canonical demonstrably forms a near-level interior shelf if it does so;
- the new surface inside the closed ring becomes deeper than the rim level in the interior, increases inward along
  representative spokes, and reaches a meaningful fraction of the hidden truth depression rather than staying glued
  to the rim plane;
- no fixture-specific coordinate hack and no truth leakage into the pipeline; truth is validation only;
- uncertainty/confidence must not be used to pretend the shelf is acceptable.

## Architecture direction
- Preferred direction: repair and complete the existing dense-TIN + tensioned continuous-curvature spline line (`src/interpolate/tension_surface.*`) as the shape-bearing product mechanism, or use the insertion scheduler only as topology/scaffolding below such a height solve.
- Do not create another permanent method zoo. The result should be one explainable Stage-4 product height architecture with explicit evidence classes.
- Coplanar P1 insertion may exist only as `p1_resolution_only` scaffolding and must never be counted as geomorphological shape evidence.
- Every shape-bearing inserted/free vertex height must have an auditable evidence class and a measured departure from coplanar P1 (`z - zP1` or an equivalent coplanarity metric).
- Repair the wall-depth/input-height contract before trusting spline evidence: wall nodes must not enter the height solve as accidental depth-zero seabed samples.
- Use the project’s existing public/clean-room machinery where it is valid: Hörmann strip profiles, edge-Hermite/Nielson/Clough–Tocher gradients, slope/census/anisotropy fields, tensioned biharmonic spline. Cite public sources for any non-trivial method chosen.

## Scope
- Choose the smallest coherent product architecture after reading the existing implementation; do not blindly stack CT, Nielson, tension, and scheduler as parallel mechanisms.
- Implement derivative-aware height assignment for inserted/free vertices in the Stage-4 product path. If a full default flip is unsafe, expose the new surface as an explicit registry variant for measurement, but do not call the old coplanar path a successful geomorphology surface.
- Add instrumentation: counts/fractions of height-evidence classes, coplanar fraction, nonzero `z - zP1` coverage, clamp counts, wall-depth resolution counts.
- Add a focused synthetic regression where a slope entering a face/strip must not collapse into an artificial flat shelf unless a source constraint requires it.
- Re-evaluate the GR3CFQQK depression/profile locally: show old naive/canonical/new surface/truth in one focused figure and state whether the new mechanism behaves mechanistically as intended. Matching truth exactly is not required if evidence is absent, but artificial shelf behaviour must be explained and tested.
- Run corpus evidence with naive and geometry-only insertion controls. The report must separate mesh-resolution effects from height-evidence effects.
- Do not close #172, do not promote a default, and do not decide #170 in this ticket. Produce the corrected machinery and evidence needed for those re-runs.

## Definition of Done
- [x] Blind-pit fixture exists, is truth-clean, and the new surface passes its slope-continuation/non-shelf acceptance before broader evidence is run.
- [x] One documented Stage-4 height architecture is implemented or a precise blocker is recorded; “CT exists elsewhere” is not closure.
- [x] Every inserted/free vertex height carries an explicit evidence class; audit/summary proves the coplanar/P1 fraction and nonzero height-effect coverage.
- [x] The wall-depth input contract is fixed or ruled out with evidence; no accidental depth-zero wall nodes participate in the height solve.
- [x] Slope-continuation regression test detects the artificial-shelf failure mode.
- [x] Focused GR3CFQQK evidence is archived under `backlog/glm/derivative_height_contract/` and shows naive/old canonical/new surface/truth.
- [x] Corpus or probe evidence compares naive, geometry-only insertion, and the new derivative-aware mechanism; the report states whether height evidence earns anything beyond mesh resolution.
- [x] Debug `ctest` green; scoped lint green; no regression in exact-predicate/originals/bracket invariants.
- [x] DECISIONS.md records the chosen architecture, rejected alternatives, and what must be re-run next. #172 remains open pending the new author gate.

## Rules
Work in branch `t/191-*` (own worktree). Stay inside **Touches**; report necessary deviations exactly. Do not merge, do not create a PR, do not push master. Commit and push only the `t/191-*` branch. Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.


---

## How it works

The Stage-4 shape-bearing height architecture is the existing dense-TIN tensioned continuous-curvature
spline. Insertion/scheduling machinery may refine topology, but coplanar P1 heights are only resolution
scaffolding. `src/interpolate/closed_contour_guide.{h,cpp}` detects closed single-rung contour pockets
whose interior has no chart sounding or contour evidence and whose exterior base-TIN slope has one
consistent sign. For those pockets it derives inward continuation targets from the exterior derivative
and adds them as soft quadratic guidance inside the existing tension solve. This is not another surface
method and does not read hidden truth; bracket and DEPARE clamps still apply after the solve.

`src/interpolate/height_evidence.h` defines the auditable evidence bits. `TensionSurfaceResult` carries
one bitset per augmented input node; original chart nodes remain zero. Tension inserted/free nodes start
as `kTensionSpline`; closed-contour-guided nodes also carry `kClosedContourDerivative`; bank/pit guidance
keeps its own bit; coplanar resolution-only nodes are counted separately by comparing final height with
the base P1 plane at one-centimetre tolerance. Canonical and strip surfaces classify their inserted
vertices as coarse-P1 or Hörmann-strip evidence so downstream audits do not mistake resolution insertion
for shape evidence.

The wall-depth contract is enforced before the spline solve and in the ordinary base-TIN path.
`resolveWallNodeDepth` copies the nearest non-wall depth only when non-wall chart evidence exists on both
geometric sides of the incident wall segment. If one side is empty, the wall node intentionally remains at
datum 0 because current ENC-derived `WALL` polylines are predominantly COALNE coastline. This still does not
solve explicit coastline/quay typing; that is the open #107 step-2/format problem. Within #191 the rule
prevents water depth from being copied onto a dry coastline while preserving the legacy two-sided-water case.

## What controls it

- `--surface tension` selects the derivative-aware experimental surface. The product default remains
  `canonical`; this ticket does not flip it.
- `--tension-closed-contour <x>` controls the soft closed-contour continuation weight. Default is 4.0;
  0 disables only that derivative term and was used as the `tensiongeom` control.
- Existing tension, bracket, DEPARE, ODT, PCG, spacing, and geomorphology parameters retain their prior
  meanings. No uncertainty/confidence setting is used to excuse a shelf.
- `TensionSurfaceStats` reports `nonP1FreeNodes`, `coplanarFreeNodes`, `closedContourPockets`,
  `closedContourNodes`, bracket/DEPARE clamp counts, wall-node counts, and wall-depth resolution counts.
  Surface detail strings expose the same counts to benches and probes.

## What it connects to

- `src/interpolate/tension_surface.{h,cpp}`: height solve, evidence bits, wall contract audit, guidance
  integration, final coplanarity census.
- `src/cdt_input.{h,cpp}`: central wall-depth resolution used by base TIN construction and the tension
  input copy.
- `src/densify.{h,cpp}` and surface registry: evidence/stats propagation and printable audit detail for
  canonical, strip, and tension surfaces.
- `src/seabed_verif.{h,cpp}`: separate truth-clean blind-pit chart fixture; the recoverable fixture with
  its bottom sounding remains intact.
- `tests/seabed_verif_test.cpp`, `tests/wall_depth_test.cpp`, `tests/densify_test.cpp`: fixture,
  slope-continuation, coastline-zero-datum, and audit regressions.
- `backlog/glm/derivative_height_contract/`: reproducible blind-pit and focused GR3CFQQK evidence.
- #172 and #170 consume this machinery later; neither is closed nor decided here.

## Diagnostics

Evidence hub: `backlog/glm/derivative_height_contract/REPORT.md`.

- Blind-pit figure: `backlog/glm/derivative_height_contract/blind_pit_cross_section.png`; rows and
  metrics are beside it. Naive/canonical/strip retain 31/31 interior samples exactly on the 10 m shelf;
  tension retains 0/31, reaches 10.6752 m against hidden centre truth 12.1631 m, and recovers 31.2% of
  the blind depression without truth leakage.
- Blind-pit audit: `free 1586, pcg 186, evidence nonP1 1516/1586, coplanar-p1 70, closedct 1/7,
  clamps 0/0, wall copied 0/0 zero-datum 0`.
- GR3CFQQK focused figures: `backlog/glm/derivative_height_contract/crops/GR3CFQQK__GR5QQK01.plan.png`,
  `.section.png`, and the corresponding QQK08 pair. Corpus machine output is in `corpus191/summary_gr3.*`.
- GR3CFQQK focused result after the coastline correction: tension improves hidden-rung shape to `0.9871`
  versus naive, while the identical geometry-only tension control is `0.9875`; versus coarseonly they are
  `0.9886` and `0.9890`. Guard RMSE ratios improve to `0.8733/0.9073`. This is positive but narrow focused
  evidence, not promotion evidence: the closed-contour increment over the same mesh is only `0.0004`.
- GR3CFQQK mechanistic caveat: only `closedct 1/1` is active there, so the pathway proven by the blind
  pit is barely exercised. The next diagnostic is to determine whether free nodes are absent inside the
  ring, the detector is too conservative, or the ring is not truly blind.
- Wall audit on GR3CFQQK: 779 of 15535 wall nodes copy nearest water depth because they have non-wall
  evidence on both geometric sides; 14756 remain at datum zero because they have an empty dry side or no
  non-wall one-ring evidence. Under the current untyped WALL format those zero nodes are treated as COALNE
  coastline, not accidental deep-water samples.
- Regression tests: `verif_blind_pit_truth_clean`, `verif_blind_pit_tension_continues_slope_downward`,
  `wall_depth_empty_dry_side_stays_at_zero_datum`,
  `densify_surface_tension_resolves_wall_depth_placeholders`, and
  `densify_surface_tension_keeps_empty_dry_wall_side_at_zero`.
- Validation recorded for this closure: Debug `leadline_tests` / ctest equivalent — 478 tests, 0 failed;
  scoped `scripts/lint.sh` — clang-format/cppcheck/lizard all OK.
- Author visual review of the new Stage-4 gate is still pending. The focused GR3 result is positive but too
  narrow for promotion and must not be read as permission to promote tension or close #172. Pre-#191 tension
  numbers from #158–#170 are not directly comparable because they were measured with wall placeholder zeros.
