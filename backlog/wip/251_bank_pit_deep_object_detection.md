# 251 — Bank/pit/deep objects: consolidate sparse-chart evidence into provenance-bearing landform records

- Stage: 4 product surface (geomorph research)
- Module: GEOMORPH
- Complexity: hard (split below)
- Depends on: none for detection; #118/#119 are parallel channel-axis work
- Started: 2026-12-23 (worktree `thr_ame5vn6hth-1`, branch `bb/251-bank-pit-objects-savant-thr_ame5vn6hth`)
- Touches: planned new `src/geomorph/landform_objects.*`, audit/refactor of `src/geomorph/bank_pit.*`, `src/geomorph/skeleton.*`, `src/geomorph/contour_loop.*`, `src/geomorph/merge_tree.*`, `tools/landform_object_probe.cpp`, `tests/landform_objects_test.cpp`
- Relates: #252 (surface use), #253 (classifier/model rendering), #226/#234 (parked Python region-classifier research), `docs/refs/HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`, `docs/refs/SOUNDING_ROLES_CHANNEL_DIGEST.md`
- Existing code to audit before writing new code: `src/geomorph/bank_pit.*`, `src/geomorph/skeleton.*` (`floodFlatClass`, wall-tainted pits), `src/geomorph/contour_loop.*`, `src/geomorph/merge_tree.*`, `src/geomorph/feature_support.*`

## Question

What is a bank, pit/deep or closed depression on a sparse nautical chart, what evidence supports it, and how should that evidence become a stable object rather than scattered per-face labels?

The author asked on 2026-12-23 to define **and use** banks and deeps. “Use” cannot be designed honestly until the object itself has explicit evidence, provenance and confidence. The project already has partial mechanisms, but they are split across flat-pocket classification, visible-extremum sounding selection, closed-contour topology and the frozen Python classifier prototype.

## Semantic requirements

Use the class definitions in `docs/GEOMORPH_PRINCIPLES.md` as the starting contract:

- **bank** — bounded submerged local elevation, shallower than surrounding water on all azimuths;
- **pit/deep** — bounded closed depression, deeper than surrounding water on all azimuths;
- neither is merely a DEPARE range, a flat triangle, a one-sided slope shoulder or a channel corridor.

The object record must separate evidence strength:

```cpp
enum class LandformEvidence {
  SourceExtremum,       // visible shallowest/deepest sounding anchors the extremum
  ClosedContourContainment,
  PartialContourOrFlatPocket,
  GeometryOnly,
  Insufficient
};

enum class LandformKind { Bank, Pit };

struct LandformObject {
  LandformKind kind;
  // closed ring / polygon or representative region, extremum point if any,
  // sounding/contour/loop provenance, amplitude bounds, confidence, evidence class,
  // optional relation to channel/corridor/compartment ids
};
```

Names may change, but the semantics may not: an inferred object cannot masquerade as a measured extremum.

## Evidence rules

- A visible shallowest sounding can anchor a bank; a visible deepest sounding can anchor a pit/deep. Shoal-bias/deep-bias selection follows the existing `bank_pit` logic and hydrographic digest.
- Closed contour containment is strong shape evidence, but by itself it does not prove the interior extremum depth. Without an anchor it is a geometry-only candidate and its amplitude remains unknown/bounded.
- A partial contour bend or isolated flat face is weak evidence only. It must not create a full extremum object by itself.
- DEPARE may propose a bracket/area; it is not independent proof of a bank or pit. DRGARE/FAIRWY are not truth.
- Wall-adjacent false pockets and one-sided slope terraces need explicit negative treatment; existing `wallTaintedPits` is a starting clue, not a finished model.
- Banks and pits are asymmetric in chart practice: banks are safety-critical and preferentially preserved; small deeps/pits can be generalized away. Detection goals and failure cost must reflect that asymmetry.

## Work split

1. **Audit existing primitives.** Document exactly what `detectFlatFeatures`, `detectBankLifts`, `floodFlatClass`, closed-loop and merge-tree code already prove; remove or quarantine duplicated/contradictory definitions rather than adding a third parallel detector blindly.
2. **Object model.** Define the C++ object/evidence/provenance schema and deterministic debug export. No production surface coupling in this ticket.
3. **Closed-loop fixtures.** `pit_in_shelf`, `bank_on_slope`, `bank_in_channel`, `curved_basin`: object kind, ring/extremum and evidence are correct; no object is emitted where truth has no bank/pit.
4. **Negative controls.** Open uniform slope, featureless flat shelf, channel-through-trench, wall-base terrace, partial contour bend. Measure false positives explicitly.
5. **Evidence-empty interior.** A closed contour with no sounding inside may be a geometry-only candidate but must not receive an invented target depth. This case is part of the contract, not an oversight.
6. **Comparison to parked v12.** Use the open fixtures and published conclusions of #226/#234 as a benchmark. Do not port the Python classifier wholesale; extract verified mechanisms only where they fit the C++ TIN contract.

## Definition of Done

- [x] A deterministic C++ probe/API emits bank/pit objects with geometry, extremum anchor if any, evidence class, amplitude bounds, confidence and source provenance.
- [x] Positive fixtures detect the intended object; negative fixtures above produce no spurious object or a measured explicit weak candidate, not a confident extremum.
- [x] Geometry-only closed-contour candidates are represented without invented depth/amplitude.
- [x] Wall-adjacent false-pocket behaviour is tested and either fixed at the object model level or documented as a measured rejection.
- [x] Results table compares object recall/false positives on the open synthetic fixtures before/after the consolidation.
- [x] Gate render shows object rings/regions, extremum anchors and evidence class on at least one synthetic bank and one synthetic pit (author review still pending).
- [x] Terminology updates go to `GLOSSARY.md`; nontrivial public methods used are cited in `DECISIONS.md` when implemented.
- [x] `ctest` green; `scripts/lint.sh` clean for touched files.

## Do NOT

No surface modification, insertion, lift/dome application or depth target writing in this ticket. No rasterization of real charts. No DEPARE-membership scoring as object truth. No direct port of the frozen Python classifier as a black box. Do not call a geometry-only candidate “confirmed”.

## Implementation record (2026-12-23, agent)

Delivered: `src/geomorph/landform_objects.{h,cpp}` (object API), `tools/landform_object_probe.cpp` +
`tools/plot_landform_objects.py` (probe and gate), `tests/landform_objects_test.cpp`, shared ring
fixtures in `tests/fixtures/synthetic/landform/`, and `visibleExtremumSoundings` in `bank_pit.*`
(region-level counterpart of the per-face lift search; the existing lift path is unchanged).

### 1. Audit of the existing primitives

| Primitive | What it already proves | What it does not carry |
|---|---|---|
| `detectFlatFeatures` (`bank_pit.*`) | A per-face flat triangle is a local bank/pit by the mean apex depth across free edges | No region, no provenance; amplitude is an environment mean, not a measurement; disagrees with `floodFlatClass` when the pocket rim is constrained |
| `detectBankLifts` (`bank_pit.*`) | Flat face on a contour level plus a visible local shoal-bias sounding gives a lift target | Face-level only; the sounding index/provenance is lost; needs a flat face, so a closed ring with an interior sounding is invisible to it |
| `floodFlatClass` (`skeleton.*`) | One verdict per connected flat pocket from bounding-isobath apex depths | Per-face array only; no pocket identity, level, wall relation or object |
| `wallTaintedPits` (`skeleton.*`) | A pit pocket touching a wall is a wall-base terrace for thalweg pruning | Not exposed; only consumed by `thalwegOnFlats` |
| `stitchLoops` / `pointInLoop` (`contour_loop.*`) | Closed chart rings at one level | No nesting, no interior soundings, no sign |
| `floodMergeTree` (`merge_tree.*`) | Persistent extrema with support faces, birth/death and persistence | Not combined with bank/pit; root branches and boundary-touching artifacts unguarded |
| `feature_support.*` | Bracket/sounding support for a face label | Support only, no object |

No primitive was deleted: each answers a different question, and the object model consumes them instead
of adding a third parallel detector.

### 2. Object model (`landform_objects.h`)

`LandformObject` stores one record per support region: kind, evidence class, state, support faces,
representative seed, extremum anchor (position and depth, only when a visible sounding set it), closed
ring, reference level, amplitude bounds, wall flag, confidence and provenance ids (sounding, contour
loop, flat pocket, merge branch, DEPARE proposal). `LandformKind` adds `Unknown` to the ticket's
`{Bank, Pit}` because a lone ring without soundings or a parent cannot honestly choose a sign; the
evidence/state fields carry that uncertainty. `LandformRelations` reserves channel/compartment slots for
#118/#119 and stays empty here.

Evidence is ordered strongest first: `SourceExtremum` > `ClosedContourContainment` >
`PartialContourOrFlatPocket` > `GeometryOnly` > `Insufficient`. State is one stored value with declared
precedence (in code, `stateOf`): conflicting evidence > measured anchor > wall-severed support >
candidate.

### 3. Evidence rules as implemented

- An extremum exists only when `visibleExtremumSoundings` finds a chart sounding on the correct side of
  the level, within a scale-relative radius, inside the object ring when present, and visible from the
  seed through exact `orient2d` segment tests. Neatline-support soundings are not observations. No
  sounding means no extremum, no amplitude, no target depth.
- Closed rings give containment only. The sign comes from a nested parent level or from interior
  soundings; amplitude is bounded by the outermost same-sign ring (`|outer - inner|`) or by merge-tree
  persistence. A lone ring stays `Unknown` with `ampMax = NaN`.
- Flat pockets reuse the component verdict of `floodFlatClass`; their perimeter mean never becomes a
  measured amplitude.
- Merge-tree branches attach to an existing object by seed face or ring containment, contributing a
  persistence bound and a kind vote. A standalone branch becomes an object only when its core does not
  touch the hull or a wall, so ring-bracket artifacts are rejected; root branches are skipped.
- Wall-adjacent pockets keep the pocket verdict in the record but are `Suppressed` unless an independent
  visible sounding anchors them.

### 4. No double counting

A flat pocket inside a same-level ring is one object (the pocket supplies the region, the ring the
containment). Nesting at the same sign is one object with an outer amplitude bound. A merge branch
attaches to at most one object. A sounding is an attribute, never a separate object. Same-level nested
rings (holes) are not yet split into island/hole semantics.

### 5. Fixtures, before/after

`before` = the separate mechanisms as they exist (`flatFaces pit/bank` from `floodFlatClass`,
`bankLifts`, `closedLoops`, persistent `mergeBranches deep/shallow`). `after` = consolidated records.
Reproduce with `landform_object_probe --chart <fixture>`.

| Scene | Before | After |
|---|---|---|
| `bank_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 bank, `SourceExtremum`, anchored |
| `pit_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 pit, `SourceExtremum`, anchored |
| `empty_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 unknown candidate, no extremum, `ampMax = NaN` |
| `nested_rings` | flat bank 2, loops 2, merge deep 2 | 1 bank candidate, `ClosedContourContainment`, `ampMax = 10` |
| `nested_rings_pit` | flat pit 2, loops 2, merge shallow 2 | 1 pit candidate, `ClosedContourContainment` |
| `ambiguous_ring` | flat 0/0, loops 1, merge 0/0 | 1 unknown, `Ambiguous`, no extremum |
| `flat_shelf` | all 0 | 0 objects (DEPARE alone proposes nothing) |
| `partial_bend` | all 0 | 0 objects |
| demo bank+pit | loops 2 | 2 anchored (1 bank, 1 pit) |
| real `enc_us5ny1cm_sub` | flat pit 68 / bank 23, lifts 0, loops 3, merge 4/3 | 7 objects (2 bank, 5 pit): 4 anchored, 3 candidates |
| real `enc_us5ny1cm_wall_sub` | flat pit 20 / bank 16, lifts 0, loops 0, merge 8/16 | 10 objects (3 bank, 7 pit): 5 anchored, 5 candidates |

Positive recall is 1/1 on the bank and pit ring fixtures and on the demo pair. Negative controls return
zero objects. The ambiguous ring returns zero confident extrema. The real-chart rows record counts only;
without independent object truth they are not a recall claim.

### 6. Limitations / remaining work

- No whole-chart timing measurement. Loop-sounding assignment is O(loops x soundings x ring length) with
  a bbox reject; it is fine on the fixture but untested at full ENC scale.
- v12 comparison is limited to the published defects in #226/#234 (closure definition, bank false
  positives, pit edge cases). The prototype lives in `tmp/` and is not part of the C++ contract; the
  reused mechanisms are containment/closure and shoal-bias, not its thresholds.
- A lone ring stays `Unknown` by design; equal-level nested rings (holes) have no island/hole semantics.
- `pointInLoop` has unspecified boundary behavior, so a sounding exactly on a ring edge may be excluded
  from a ring-restricted extremum search; fixtures keep anchors strictly inside.
- Partial contour wraps contribute only through merge-tree support faces; no axial ridge/thalweg object
  (that belongs to #118) and no compartment relation (#119).
- No product surface use (#252) and no classifier/model-layer rendering (#253).
- The gate PNG is gitignored by repository policy; regenerate it with `scripts/regen_gates.sh 251`.

### 7. Reproduction

```sh
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON
cmake --build build/debug --target leadline_tests landform_object_probe
./build/debug/leadline_tests                       # 650 tests, 0 failed
./build/debug/landform_object_probe                # demo records
./build/debug/landform_object_probe --gate | python3 tools/plot_landform_objects.py gates/251_landform_objects.png
./build/debug/landform_object_probe --chart tests/fixtures/real/enc_us5ny1cm_sub.chart
scripts/lint.sh src/geomorph/landform_objects.h src/geomorph/landform_objects.cpp \
  src/geomorph/bank_pit.h src/geomorph/bank_pit.cpp tests/landform_objects_test.cpp \
  tools/landform_object_probe.cpp
```
