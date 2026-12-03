# 153 — Canonical adaptive insertion scheduler: living candidates on the current TIN

- Audience: the executor agent who will implement the insertion core.
- Stage: 4 (geomorphology/advisory surface)
- Module: INTERPOLATE / CDT / VALIDATE
- Complexity: large
- Depends on: #078 incremental insertion scaffold, #145–#150 strip measurements, #152 greedy negative
- Blocks: any production insertion default; later channel/bed insertion work including #139
- Status: new

## Goal

Replace the current batch-oriented insertion logic with one canonical adaptive scheduler. On every
step the scheduler inspects the **current TIN**, generates insertion candidates from all relevant
chart/surface evidence, scores them by one comparable priority rule, inserts only the winner (or an
explicitly atomic small group), updates the triangulation, invalidates stale candidates, regenerates
candidates in the changed region, and repeats.

This is the architecture task. It is not a request to tune `flatEarsOnly`, `flatEarsShallowOnly`,
spacing, or any other ear-specific switch.

## Why

The current strip path treats flat ears as static insertion targets. `strip_refine::collectPass`
collects candidates from all current faces, accepts many of them into the input, and only then rebuilds
the TIN. That ordering is wrong for two independent reasons:

1. an ear may collapse after a nearby insertion because CDT legalization flips diagonals;
2. an ear may be only a temporary triangulation artifact, not primary seabed morphology.

The GR4APP12 insertion map (`gates/strip_insert_1000_map_gr4.png` and
`gates/strip_insert_1000_zoom_gr4.png`) shows the consequence: with exactly 1000 insertions, points form
chains along contour bends instead of covering the slope according to independent surface need.

#152 also closed greedy edge-split as a measured negative: elastic edge-kink smoothing reduced energy
but did not improve Band-5 RMSE (15-pair geomean ratio 1.0010). Do not revive that z-rule. The open
problem is not “another queue variant”; it is a correct living-candidate architecture plus independently
grounded `(x, y, z)` evidence.

## Canonical loop

```text
state = current TIN
repeat:
  candidates = generate(state) from all active evidence sources
  candidates = validate against the exact current topology
  winner = highest-priority candidate by the common metric, deterministic tie-break
  if no winner: stop
  insert winner point, or winner group only if group atomicity is explicit and justified
  locally update CDT/topology
  invalidate every candidate whose owner face/edge/patch version disappeared or changed
  regenerate candidates in and around the changed cavity
  revalidate surviving candidates before they can win again
```

Important: “insert one winner” is the default because every insertion can change the meaning of every
nearby candidate. A group insertion is allowed only when the group is the actual unit of the evidence
(for example a surface patch whose control samples are designed together) and its internal points are
non-conflicting under exact geometry. Otherwise the first point is inserted and the rest of the group is
regenerated on the new TIN.

## Candidate model

A candidate must carry more than `(x, y, z)`:

- **reason/kind** — long edge, coarse face, flat ear, contour-correspondence need, Coons/surface patch,
  channel-axis/bed evidence, or another registered evidence source;
- **owner topology** — face, edge, rung pair, patch, axis segment, or another explicit owner;
- **owner version/generation** — enough to prove the owner is still the same topological object;
- **proposed geometry** — one point or an explicit group, integer-grid coordinates;
- **height evidence** — the source of z and its hard bracket/clamp;
- **priority payload** — the measured current-state quantities used by the common metric;
- **spatial identity** — deterministic key used for dedup and loop prevention.

A stale candidate must never insert. If its owner disappears but the same physical need remains, a new
candidate may be generated at the same or nearby location; that is a new candidate, not execution of a
stale one.

## Metric requirements

The metric is a core design deliverable, not an implementation detail.

- Local defect magnitudes must be recomputed on the live TIN: edge length, face coarseness, ear
  flatness, surface/isobath error proxy, or patch mismatch are meaningless after topology changes.
- Global normalisation and tie-break scales must be stable for a chart/run; they must not oscillate
  merely because one diagonal flipped.
- Heterogeneous reasons cannot be compared by raw unlike units (“metres of edge” vs “flat-face count”
  vs “Coons residual”). The task must define either:
  1. one marginal-benefit currency, preferably expected reduction of chart-visible surface/isobath
     defect per inserted point; or
  2. an explicit ordered priority lattice with deterministic intra-class scoring.
- The chosen rule must be documented with a small worked example before implementation.
- Tie-breaks must be deterministic and must not depend on hash iteration or wall-clock order.

## Evidence generators

Generators are not separate production algorithms. They are candidate producers feeding the one
scheduler. Initial generators to consider, in no priority order:

- long/free-edge or coarse-face under-resolution;
- flat contour-bend ears, only as one evidence source among others;
- contour-correspondence/strip morphology;
- surface-patch needs such as Coons/Clough-Tocher samples where those methods are valid;
- channel/bed-axis evidence when #139/#140 supply it.

The existence of several generators must not recreate the old mechanism-flag zoo. There is one insertion
operator and one queue. Runtime controls are numeric parameters or data-derived thresholds, not booleans
that select contradictory insertion architectures.

## Topology and invalidation requirements

1. Use exact integer geometry and keep originals immutable.
2. Insert strictly inside valid water faces; no constructed intersections.
3. CDT constraints/walls remain fixed.
4. The implementation must know exactly which faces/edges vanished and which were created by each
   insertion/flip. Full-mesh candidate regeneration after every point is acceptable only as a correctness
   baseline, not as the final performance design.
5. Candidates outside the affected cavity may survive only after validation that their owner and metric
   inputs are unchanged.
6. Journal inserted and rejected spatial identities so the scheduler cannot oscillate
   insert → flip → insert nearby → reverse-flip forever.
7. Runtime must be corpus-viable: a full rebuild per insertion on a 20k–50k-node chart is not acceptable
   as the final implementation.

## Required falsification tests

Add focused tests before any corpus claim:

1. **Ear-collapse test:** construct a small mesh where an independent long-edge/coarse-face insertion
   causes CDT legalization that removes a flat ear. The scheduler must not also insert the pre-existing
   ear candidate.
2. **Stale-owner test:** a candidate whose owner face/edge is removed by insertion cannot fire even if
   its `(x, y)` remains inside some new face.
3. **Regeneration test:** if the same physical need remains after retriangulation, a fresh candidate is
   generated and explicitly versioned as new.
4. **Determinism test:** identical input gives byte-identical insertion order, coordinates, heights, and
   final TIN.
5. **Invariant tests:** originals exact, brackets unviolated, no inverted triangles, constraints/walls
   unchanged.
6. **Group semantics test:** a multi-point surface-patch candidate either inserts atomically under the
   documented rule or is regenerated after the first insertion; it must not silently execute stale group
   members.

## Measurement and gate

Implementation is not enough. The task needs visual and quantitative proof:

1. a map image in `gates/` showing input contours, soundings, and inserted points for a real chart at a
   controlled numeric budget (use the new insertion-map diagnostics rather than ad hoc scratch);
2. a zoomed map where the reviewer can see whether points lie on morphology/scales that make sense;
3. a candidate-audit diagnostic showing, for a small run, which candidates were generated, invalidated,
   regenerated, rejected, or inserted;
4. runtime on at least one large real chart;
5. only after the scheduler exists, a separate corpus measurement decides whether any height model using
   it improves Band-5 RMSE. This task does **not** by itself authorize changing the production default.

## Explicit non-goals

- no revival of greedy edge-split elastic z relaxation as a production mechanism;
- no new permanent zoo of insertion variants;
- no promotion of the scheduler itself as a depth-quality result — it is infrastructure;
- no Stage-5 navigation/passability work;
- no chart-specific constants;
- no change to the production `leadline densify` default.

## Likely implementation order

1. Write the candidate/metric model and the worked example in the task or `DECISIONS.md` before coding.
2. Build a small scheduler core around explicit topology versions and a deterministic priority queue.
3. Implement local invalidation/regeneration first on synthetic fixtures.
4. Port one or two simple generators (coarse/long-face need and flat ears) to prove the architecture.
5. Add the ear-collapse falsification test.
6. Add map/audit diagnostics and measure on `GR4APP12` or another large real chart.
7. Only then discuss integrating richer morphology/surface-patch height sources.

## Done definition

#153 is done only when the canonical loop exists outside `patch_lab`, the falsification tests pass, the
visual gate shows insertion positions driven by current-state evidence rather than a static ear census,
full `ctest` and scoped lint are green, and the documentation records the exact candidate lifetime,
group-insertion, and metric rules. If the common metric cannot be made commensurable and stable, stop and
record that as the blocker instead of papering over it with another flag.
