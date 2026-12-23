# 119 — Embayment/corridor geometry: detect the water compartments that can carry an expected channel axis

- Stage: 4 product surface (geomorph research)
- Module: GEOMORPH
- Complexity: hard (split below; geometry only, no depth assignment)
- Start date: 2026-12-23 (bb worktree worker `thr_auuxqecw5b`)
- Depends on: none for the detector; #118 consumes its output
- Touches: planned new `src/geomorph/embayment.*`, possible reuse of `src/geomorph/skeleton.*` / contour-topology helpers, `tools/embayment_probe.cpp`, `tests/embayment_test.cpp`, `tools/plot_embayment.py`
- Relates: #238 (source-supported channel axes), #251 (bank/pit objects), #226/#234 (parked region-classifier research), `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` §B–C
- Supersedes: the original 2026-07 #119 “non-DRGARE navigation channel” scope. The DRGARE/FAIRWY retune was retracted in #233; this ticket is chart-geometry detection, not use of navigation object classes as truth.

## Question

Which parts of the chart are objectively an **embayment** or an **elongated water corridor** whose shape can carry an expected channel axis — especially a bay whose interior has no soundings and no directly entering isobath?

The author’s target case is not “an empty triangle”. It is a bounded water compartment with geometry: a coastline/land boundary, a mouth or outer closure, a bay-head direction, sometimes islands/holes and sometimes nested sub-bays. Without that object, a skeleton or centreline has no meaningful endpoints and no opposite banks.

## Why now

Author steer, 2026-12-23: expected thalwegs must be reconstructed **particularly where a bay is closed off from the isobath directly**. Current code cannot do this:

- `thalwegFromChart` / `contourSkeleton` work from contour-derived flat pockets; coastline walls do not act as contour vertices, so an evidence-empty bay bounded mainly by land/coastline is outside the method.
- #238 detects axes from depth evidence on an internal analysis grid; it cannot infer a geometric axis where depth evidence is absent.
- The old #119 corridor formulation was tied to non-DRGARE navigation channels. The needed object is broader and more basic: water-compartment/corridor geometry, regardless of whether it is a navigation channel.

## Evidence base

Read `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` §B–C before choosing a mechanism. Public precedents include coastline angularity/headland-edge extraction (Swirad & Rees 2015, exact supplementary code), epsilon-convex coastal-bend hierarchy (ICEDAP 2023), water-polygon boundary segmentation/base points (BPSplit 2020), and the older near-parallel-isobath corridor idea from the original #119. The ticket does **not** prescribe one method; the choice must be justified by fixtures.

## Scope

Produce a deterministic, chart-only, vector/TIN-native candidate representation along these lines (names may change during implementation):

```cpp
enum class WaterCompartmentKind { Embayment, OpenCorridor, FlatPocket, JunctionNetwork };

struct WaterCompartment {
  WaterCompartmentKind kind;
  // boundary provenance: coastline/land segments, DEPARE/contour boundary segments, wall segments
  // mouth/open closure and head/inflow/outflow/base points with provenance
  // holes/islands, width/area/elongation, parent/child scale relation if present
  double confidence;
};
```

The detector may use coastline/land geometry, DEPARE extent/brackets, contour topology and chart scale/spacing. It must not use DRGARE/FAIRWY as landform truth and must not rasterize real charts. It may use exact predicates and integer-grid topology. Any scale threshold must be derived from chart spacing or an explicit scale hierarchy, not tuned per chart.

## Work split

1. **Geometry object and invariants.** Build the compartment representation and deterministic debug export. First fixture: one concave bay with no soundings and no internal positive isobath; detect it once, with stable mouth endpoints and head direction.
2. **Candidate mechanisms.** Compare at least a coastline/boundary-shape detector and a corridor/flat-pocket detector on open fixtures. Keep mechanisms separable; do not bake an untested hybrid into production.
3. **Topology cases.** Forked inlet, island/hole, nested bay, and a corridor bounded by near-parallel isobaths. Record parent/child or branch structure where the geometry supports it.
4. **Negative controls.** Straight/open coastline, featureless flat shelf, closed pit/basin, wall-base pocket. These must not automatically become channel corridors merely because they contain flat water.
5. **Real-chart screen.** Run on at least two available real ENC fixtures/charts, export overlay gates, and record false positives/false negatives qualitatively without spending blind data.

## Definition of Done

- [ ] A C++ detector or probe emits deterministic compartment candidates with boundary provenance, mouth/head/base points, holes and scale/shape measures.
- [ ] Positive controls: evidence-empty bay, forked inlet, island/hole and near-parallel corridor are detected with correct topology.
- [ ] Negative controls: open shelf/straight coast and closed depression do not yield spurious elongated channel compartments.
- [ ] No candidate polyline or boundary crosses land, walls or holes under exact predicates; original chart vertices and depths are untouched.
- [ ] A gate render shows polygon/boundary, mouth/head/base points and hierarchy on at least one synthetic bay and one real chart.
- [ ] Chosen mechanism and rejected alternatives are recorded in this ticket with citations; any adopted terminology goes to `GLOSSARY.md`, any nontrivial public method to `DECISIONS.md` when implemented.
- [ ] `ctest` green; `scripts/lint.sh` clean for touched files.

## Do NOT

No rasterized real charts. No depth interpolation and no surface modification in this ticket. No DRGARE/FAIRWY/depth-area membership as proof of a channel. No hidden per-chart constants. Do not turn a closed pit into a channel corridor merely because it is concave; pits/deeps are #251.
