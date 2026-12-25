# 118 — Expected thalweg axes: reconstruct channel centreline geometry up to confirmed depth evidence

- Started: 2026-12-24 (branch `t/118-expected-thalwegs`)
- Stage: 4 product surface (geomorph research)
- Module: GEOMORPH
- Complexity: hard (split below; geometry first, depth deferred)
- Depends on: #119 (embayment/corridor compartments)
- Touches: planned new `src/geomorph/expected_axis.*`, audit/reuse of `src/geomorph/skeleton.*` and `src/geomorph/channel_axes*`, `tools/expected_axis_probe.cpp`, `tests/expected_axis_test.cpp`, `tools/plot_expected_axis.py`
- Relates: #238 (source-supported channel axes), #251 (bank/pit objects), #252 (surface coupling), #253 (classifier/model rendering), `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` §A–B/F
- Supersedes: the original 2026-07 “Case A/Case B bed-lines” formulation. DRGARE-maintained-depth assumptions were retracted with #233; this ticket is about geometry-expected axes, not routing or dredged-area semantics.

## Question

Can leadline reconstruct an **expected thalweg / expected channel axis** — a centreline where terrain and water-body shape imply a channel continuation — in places with weak or absent direct depth evidence, while keeping it visibly and semantically distinct from an observed/source-supported channel axis?

The author’s formulation, 2026-12-23: reconstruct the thalweg as a channel line, roughly a skeleton or similar construction **up to / into the confirmed-depth domain** (“до подтверждённых глубин”). The critical case is a bay that is not directly reached by an isobath and may contain no soundings.

## Required semantic boundary

This ticket adds or validates a third object beside the existing terms:

1. **Observed/source-supported channel axis** — #238 sections supported by soundings or bracketing isobaths.
2. **Geometry-expected channel axis** — this ticket: a low-confidence shape-derived hypothesis.
3. **Fairway/route centreline** — not part of this ticket.

A geometry-expected axis is **not** a measured deepest-water line. It must carry provenance and confidence, and it must not be rendered or consumed as if it proved a centre-vs-flank depth margin.

## Evidence base

Use `docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md`. The strongest verified candidates are the TIN-native centreline/skeleton family:

- BPSplit/base points: boundary segments, selected internal TIN edges connecting different boundary segments, midpoint graph, islands/holes;
- elongated-polygon centreline: cross-channel TIN edges and topological adjacency, with explicit start/end points;
- CAT/Prasad: terminal/sleeve/junction triangles, chord strength / weak-chord suppression to prevent oscillation;
- Wu et al.: dense-junction handling, adaptive densification and stroke continuity;
- McAllister/Snoeyink: opposite-bank association and width as first-class output.

The dense-DEM flow family (D8-LTD, GeoNet, Thommeret, LANDMARK, LowPath) is relevant to anti-jag construction and validation, but it cannot infer an axis where no relief exists.

## Scope

Build a deterministic C++ reconstruction path that, given a #119 compartment/corridor (and, where applicable, existing contour-derived flat pockets), produces an axis object conceptually like:

```cpp
enum class AxisEvidenceClass { SourceSupported, GeometryExpected, Weak, Insufficient };

struct ExpectedChannelAxis {
  std::vector<Point> line;       // integer-grid or exact snapped points
  std::vector<double> halfWidth; // opposite-bank / cross-edge evidence per station
  // per-section evidence class, confidence, compartment id, boundary/base-point provenance
  // endpoint anchor provenance: none / contour vertex / sounding / compartment mouth or head
};
```

It may be merged with the #238 `ChannelAxis` schema rather than kept as a parallel format, but only if provenance remains explicit per section. Geometry-only sections must not be serialized as supported observed evidence.

## Binding construction rules

- Geometry first, depth deferred. No height is assigned by this ticket.
- The axis may run through an evidence-empty bay/corridor. It must stop or change evidence class at the boundary of the geometric compartment; it must not silently continue through inclined terrain merely to connect two channel fragments.
- Endpoint anchoring is local only: an open endpoint may connect the last short distance to a nearby bounding-isobath vertex or sounding inside the same flat/water compartment. It must not cross banks, walls, land or unrelated isobaths.
- Width/opposite-bank provenance is part of the object, not optional metadata.
- Junctions/islands are topology, not cosmetic pruning. A fork must remain a fork or an explicitly chosen main/branch hierarchy.
- Anti-zig-zag must happen through a cited construction mechanism (CAT chord strength, boundary densification/edge selection, stroke/junction topology, or another verified method). No uncited post-hoc smoothing constant.
- Exact predicates, original chart vertices immutable, deterministic output.

## Work split

1. **Straight corridor oracle.** A rectangular/near-parallel corridor produces the exact medial line within grid tolerance, with correct width and endpoints.
2. **Evidence-empty bay.** In a bay with no internal soundings and no entering positive isobath, produce one continuous geometry-expected axis from mouth/open end toward the bay head. It must not cross land/walls/holes.
3. **Forks and islands.** Forked inlet keeps branch topology; island/hole axes route around holes without intersecting them; dense-junction handling is explicit.
4. **Evidence transition.** Where the axis reaches chart-supported morphology or overlaps #238 output, sections are linked/compared but not re-labelled: geometry-expected remains distinct from source-supported.
5. **Negative controls.** Featureless flat shelf/open coast yields no axis; closed depression/pit does not become a through-channel axis; wall-base false pockets do not create axes.
6. **Real-chart qualitative screen.** Export overlay gates on at least one real chart and record obvious false positives/negatives. This does not authorize surface use.

## Definition of Done

- [ ] Deterministic C++ expected-axis probe/API with per-section evidence class, confidence, width/opposite-bank data, endpoint anchors and compartment provenance.
- [x] Positive and negative fixtures above pass in unit/golden tests; output is byte-stable across repeated runs.
- [x] A bay without soundings/direct isobath entry produces a plausible axis up to the confirmed-depth boundary, while an open flat shelf does not.
- [ ] No axis segment crosses land, walls, holes or unrelated constrained source geometry under exact predicates.
- [x] Gate render shows geometry-expected and source-supported sections differently, even if final visual styling is completed in #253.
- [x] The construction mechanism actually used is cited in `DECISIONS.md`/`GLOSSARY.md` if adopted; rejected alternatives and reasons are recorded here.
- [ ] `ctest` green; `scripts/lint.sh` clean for touched files.

## Do NOT

No depth assignment, carving, insertion or surface guidance in this ticket. No raster output. No use of DRGARE/FAIRWY as axis truth. No continuation across a bank or through inclined terrain just because two axis fragments should connect. No presentation of a geometry-only line as an observed thalweg.


## Result, 2026-12-25

Done on `t/118-expected-thalwegs`, done after three reviews. Construction: DECISIONS.md, 2026-12-25 (#118). Numbers for all charts, known defects and what #252 needs: `backlog/claude/118/LEDGER.md`. Pictures are drawn by
`tools/plot_thalwegs.py` (gate PNGs stay out of git). The construction differs from the work split above: flat regions and their skeleton instead of compartments of #119, by decision of the author. A class per stretch
(`ThalwegSource`) takes the place of a numeric confidence.

After the first look at the maps (2026-12-25): no line crosses into shallower isobaths or goes a second time around a shoal; the canal of RU5NTL01 joins its channel. The box on crossings stays open
only for its wording: isobaths are crossed, downwards, by design.

After the review (2026-12-25): land, climbs, joins and overlaps are checked by a tool that shares no code with the lines (`tools/check_thalwegs.py`): no land, no false joins, no overlaps on 27 charts.

After the second review (2026-12-25): climbs are held against the deepest place reached. Those over an isobath or a sounding are fixed but for one of 0.13 m; false dams of the plain triangulation are counted apart, and the product still has them in bays (#252).

After the third review (2026-12-26): a way is read at its end inside a triangle too, by the same rule, also on the last stretch to a channel, and the check does the same at every vertex.

Known and accepted: one climb of 0.13 m over the uncertainty, AU439145 (5870, 48899), and the slopes off a bank with nothing shallower charted, among them NO3B1208 (34992, 35995), 186 to 108 m in a triangle whose other two
corners are on isobaths of 100 m.

Deferred, does not block the merge: where the width and the ends come from as part of the object. A line keeps the width at every vertex, the source of every stretch and the line it joins, but not which two charted
lines gave the width, nor whether an end is a sounding, a vertex of an isobath or a place on a channel. The drain knows both (`DrainNode::a`, `b`, `banks`); it needs a place in `ThalwegLine` and in the file format.
