# 115 — Vertex provenance (source vs inserted) before geomorph point insertion

- Stage: 4 (geomorphology) — pipeline/insertion foundation
- Module: cdt / dcel / export / validate
- Complexity: medium
- Depends on: 098 (upscale/rebuild umbrella), 040 (refine/Steiner insert operator), 085 (probe viewer)
- Related: 063 (geomorph-worse-than-naive spike)
- Start date: 2026-07-02

## Status

NEW. Written from a 2026-07-02 audit of what breaks once inserted (Steiner) points become real
mesh content instead of a throwaway side channel.

## Problem (what is wrong now)

Nothing today distinguishes an **original chart vertex** (sounding/contour node — immutable per
CLAUDE.md constraint 2) from an **inserted Steiner point** in exports or diagnostics. That
distinction doesn't matter yet only because inserted points currently go nowhere real. Once
insertion feeds an actual surface, three things break:

**(a) False synthetic soundings.** `emitExtremaSoundings` (`src/export/viewer_data.cpp:263`)
labels any TIN node deeper/shallower than all its adjacent nodes a "pit/bank sounding" — it
walks `nodeAdjacency` built from `d.edges` and checks `d.tinNodeZ[i]` against every neighbor,
with no provenance check at all. An inserted interior point that happens to be a local extremum
of its neighborhood will be emitted as if it were a real chart sounding.

**(b) Consistency invariant assumes vertex == source datum.** The #103-family consistency/
self-diff tests assert exact-Z reproduction of chart vertices. That assumption is vertex-index-
blind: it holds today because every vertex *is* a source datum, but breaks the moment inserted
nodes share the same vertex array with no marker saying "don't check exactness on me."

**(c) Inserted points currently feed no surface — they are drawn floating.** Today's Steiner
inserts run through `ProbeInsertSink` into a throwaway `CdtInput` that never becomes the mesh
any surface renders from: `src/main.cpp:361` `upscalePhasesToProbe` builds
`leadline::CdtInput in = leadline::cdtInputFromChart(mesh.chart)` fresh, runs `refine` into it
via the sink purely to capture *where* points would land, and never plugs `in` back into
`mesh.tin`. Meanwhile the viewer's own displayed surface comes from a k×k rendering lattice
(`src/export/viewer_data.cpp:91` `buildLattice`, explicitly commented "Rendering
sub-discretization only ... this is NOT point insertion") that doesn't contain the inserted
points either. Net effect (the 063/085 gap): inserted points are drawn as floating orange dots
(`"upscale/refine (Steiner)"`, `#ff8a3d`) over a surface that structurally cannot contain them.

**What already survives insertion, unaffected**, because they are index-based and re-read the
mesh at call time rather than caching vertex identity: `collectEdges`/`emitChartEdges`,
`classifyAll`/`featureSupported`, section/profile golden (`writeSectionGolden`), `inspect_at`
sampling, and `src/validate/geometry_snapshot.{h,cpp}` — which was *built for* insertion
already (`MeshDiff::movedSourceVertices`, `createdVertices`, `maxZDelta`, see
`geometry_snapshot.h:46,50,55`). Provenance work should extend this existing seam, not invent a
parallel one.

## Plan sketch

- Add a provenance tag on TIN vertices: `enum class VertexOrigin { SourceContour, Sounding,
  Steiner }` (or fold into existing vertex metadata if a suitable field already exists — check
  before adding a new one). Thread it through the `.tin` on-disk format and `ViewerData` so it
  survives export.
- Gate `emitExtremaSoundings` to source-only vertices (`VertexOrigin != Steiner`) before calling
  a node a pit/bank sounding.
- Extend the consistency test to split into two assertions instead of one blanket one:
  original-vertex-exactness (existing invariant, now scoped to `SourceContour`/`Sounding`) and
  inserted-point-in-bracket (a new Steiner-scoped check reusing the bracket invariant already
  defined project-wide — CLAUDE.md "Bracket" acceptance criterion — rather than inventing a
  second bracket definition).
- This is explicitly a **prerequisite**, not a fix to (c): actually wiring inserted points into
  a real surface is #098's job. This task only makes it possible to trust diagnostics once that
  wiring happens — do not use this task to also solve (c).

## Acceptance (DoD)

- A synthetic run with forced insertion (small `maxIterations`, deterministic seed) shows
  **zero** extrema-soundings emitted on Steiner-origin nodes — a tool prints the count (extend
  `emitExtremaSoundings` or a companion diagnostic to report `sourceExtrema` vs
  `steinerExtremaSkipped`, and assert the latter matches the total Steiner-extremum count found
  by a naive unfiltered pass, proving the gate actually fired rather than there being nothing to
  filter).
- Consistency test is split into `original-exact` and `inserted-bracket` assertions (two named
  test cases or two clearly separated assertions in the existing test file); both green under
  `ctest`.
- `ctest --output-on-failure` green end to end.

## Self-check (before showing author)

Does "zero extrema-soundings on inserted nodes" actually exercise a case where an inserted node
*would have been* flagged without the gate (i.e. is the fixture's insertion producing at least
one local extremum among Steiner points), or is the count zero merely because insertion is
sparse/boundary-only in the test fixture? Confirm by running the same extrema check with the
provenance gate disabled and checking the pre-gate count is nonzero.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current and PROMOTED — #117 part 3 delivered the measured justification: on a refined
mesh every estimator stencil that includes P1-z Steiner nodes reproduces the P1 plane (closure
collapses to ~0 across all configurations — the field is self-referential). Provenance is the
prerequisite for 092/091 fits (original chart nodes only) and for ANY insertion coexisting with
the estimator.
CHECK SOUNDING: `upscale_lab --tune` on the refined mesh: closure must RECOVER to base-mesh levels when
fits are restricted to original-provenance nodes (today: base ~49.5% vs refined ~0-9% — that gap
IS the measurement).


## Verdict (2026-11-30 — FOLDED into #147 / #148)

CLOSED (folded). Problem analysis and acceptance invariants (`Original` vs `Inserted` vertex
provenance, `emitExtremaSoundings` guard against fake Steiner extrema, and split `original-exact` /
`inserted-bracket` checks) are absorbed directly into the active strip-densification track:
- **#147** (`backlog/new/147_sounding_aware_elastic_strip_relaxation.md`) — provenance model + unit invariants;
- **#148** (`backlog/new/148_wire_strip_densify_into_pipeline_and_viewer.md`) — `emitExtremaSoundings` guard + end-to-end pipeline gate.
Moved to `backlog/completed/` as historical design reference so `backlog/new/` has no duplicate work.
