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
- [ ] One documented Stage-4 height architecture is implemented or a precise blocker is recorded; “CT exists elsewhere” is not closure.
- [x] Every inserted/free vertex height carries an explicit evidence class; audit/summary proves the coplanar/P1 fraction and nonzero height-effect coverage.
- [x] The wall-depth input contract is fixed or ruled out with evidence; no accidental depth-zero wall nodes participate in the height solve.
- [x] Slope-continuation regression test detects the artificial-shelf failure mode.
- [ ] Focused GR3CFQQK evidence is archived under `backlog/glm/derivative_height_contract/` and shows naive/old canonical/new surface/truth.
- [ ] Corpus or probe evidence compares naive, geometry-only insertion, and the new derivative-aware mechanism; the report states whether height evidence earns anything beyond mesh resolution.
- [ ] Debug `ctest` green; scoped lint green; no regression in exact-predicate/originals/bracket invariants.
- [ ] DECISIONS.md records the chosen architecture, rejected alternatives, and what must be re-run next. #172 remains open pending the new author gate.

## Rules
Work in branch `t/191-*` (own worktree). Stay inside **Touches**; report necessary deviations exactly. Do not merge, do not create a PR, do not push master. Commit and push only the `t/191-*` branch. Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.


---

## Current implementation state (2026-12-09, not closure)

The ticket was briefly moved to `completed/`; that was premature and has been reversed. What exists now:

- the truth-clean blind-pit fixture and the slope-continuation regression are real and retained;
- `--surface tension` still proves the controlled mechanism: in the blind pit it has seven qualifying free
  nodes inside the closed 10 m ring, accepts the ring, removes the artificial shelf, and reaches 31.2% of the
  hidden centre depression without truth leakage;
- the registered `canonical` product entry now uses the insertion scheduler only as topology/scaffolding and
  solves inserted-node heights with the derivative-aware tension spline on that same mesh, without changing
  the registry selection or product default. On the blind fixture this audit is `nonP1 999/1024`, so the
  height-solve wiring itself is real;
- however the canonical scheduler topology still inserts **no free node inside the blind ring**:
  `RINGDIAG canonical ... free=0 ... reject=no_free_nodes_inside`. Consequently canonical remains on the
  10 m shelf there (`31/31`, recovery 0). The precise open blocker is therefore not the height solver but the
  insertion-topology contract: unless derivative-relevant blind pockets receive degrees of freedom, a height
  solve has nothing to shape. This must be repaired architecturally, not by a fixture-specific coordinate hack;
- untyped ENC/COALNE walls now remain at coastline datum 0 in surface paths. Geometry no longer infers wall
  type from water on two sides. The stub-depth/every-caller-must-resolve protocol is still leaky and full
  typed-wall repair belongs to #192 item 1;
- exact GR3 holdout-ring diagnostics are archived in
  `backlog/glm/derivative_height_contract/gr3_ring_diagnostic.txt`. They show that the hidden 10 m reference is
  a broad multi-line feature, not one blind single-rung pocket; rings intersecting it are rejected because
  chart evidence exists inside them. The single accepted ring in the exact run is unrelated to the hidden
  reference. Thus the earlier `closedct 1/1` did not demonstrate value on the actual GR3 depression.

The focused GR3 numbers archived in `corpus191/` were measured before this canonical product rewiring and
before the final untyped-wall correction. They are historical context only, not current product evidence.
Do not rerun broad corpora until the central confidence/SegmentIndex performance defect is controlled (#193).
