# 251 — Bank/pit/deep objects: consolidate sparse-chart evidence into provenance-bearing landform records

> **Closed 2026-12-25:** banks, pits and drying ground are objects with evidence and provenance (`src/geomorph/landform_objects.*`; probe `landform_object_probe`), 3391 objects on 28 charts.
> State: library and probe only; the product does not use them yet. Use in the surface is #252, drawing is #253. The author has not looked at the renders yet.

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
- [x] Gate render shows object rings/regions, extremum anchors and evidence class on at least one synthetic bank and one synthetic pit, and on one real whole chart (§10; author review still pending).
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

- A **ring** object takes its extrema from `assignLoopSoundings`: each chart sounding belongs to its
  innermost containing ring, so containment is membership and seed visibility is not applied. The
  ring's own shallowest/deepest mark sets the anchor; a mark in a child ring is that child's evidence.
  Neatline-support soundings are not observations.
- A **ring-less** object (flat pocket or standalone merge branch) uses `visibleExtremumSoundings`: a
  chart sounding on the correct side of the level, within 3x the region scale, visible from the seed
  through exact `orient2d` tests, **and inside the object's own support** (one of its faces). No
  sounding means no extremum, no amplitude, no target depth.
- **One sounding anchors at most one object.** When two objects claim the same sounding, the object
  with the smaller support scale keeps it (ties: lower object index).
- Closed rings give containment. The sign comes from a nested parent level or from interior soundings;
  a ring whose soundings straddle its level, or contradict its enclosing ring, is `Ambiguous` and
  claims no extremum. `ampMax` is the distance to the nearest charted isobath on the extremum side of
  the ring level (`20-10 = 10` for a 10 m pit ring with a 20 m level); it is `NaN` when no such level
  exists. An enclosing level in the other direction bounds nothing: a bank can always be shallower.
  Merge-tree persistence ranks branches but is not an amplitude bound and is not stored in `ampMax`.
- A ring at or above the drying line (level <= 0) is not a submerged bank (`GEOMORPH_PRINCIPLES`
  P-ba2): it is `Island` when the chart's `LAND` or coastline data lies inside it, otherwise
  `DryingShoal`. It stays in the output as an explicit candidate, never silently dropped.
- Flat pockets reuse the component verdict of `floodFlatClass`; their perimeter mean never becomes a
  measured amplitude.
- Merge-tree branches attach to an existing object by seed face or ring containment, contributing a
  kind vote. A branch whose core touches the hull or a wall is rejected in both paths (standalone and
  attached), so ring-bracket artifacts cannot vote; root branches are skipped.
- Wall-adjacent pockets keep the pocket verdict in the record but are `Suppressed` unless an independent
  visible sounding anchors them.

### 4. No double counting

A flat pocket inside a same-level ring is one object (the pocket supplies the region, the ring the
containment). Every ring that is a leaf, or that owns soundings in its annulus, is one object; an
enclosing ring is sign evidence for its interior, not an amplitude bound and not a second record of
the same extremum. A merge branch attaches to at most one object. A sounding anchors at most one
object. A sounding is an attribute, never a separate object. Same-level nested rings (holes) are not
yet split into island/hole semantics.

### 5. Fixtures, before/after

`before` = the separate mechanisms as they exist (`flatFaces pit/bank` from `floodFlatClass`,
`bankLifts`, `closedLoops`, persistent `mergeBranches deep/shallow`). `after` = consolidated records.
Reproduce with `landform_object_probe --chart <fixture>`.

`flat` = flat-pocket faces pit/bank from `floodFlatClass`; `merge` = persistent merge branches
deep/shallow; `loops` = stitched closed rings; `lifts` = `detectBankLifts`.

| Scene | Before (separate mechanisms) | After (consolidated record) |
|---|---|---|
| `bank_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 bank, `SourceExtremum`, anchored 4 m |
| `pit_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 pit, `SourceExtremum`, anchored 16 m |
| `empty_ring` | flat 0/0, lifts 0, loops 1, merge 0/0 | 1 unknown candidate, no extremum, `ampMax = NaN` |
| `nested_rings` | flat 0/2, loops 2, merge deep 2 | 1 bank candidate, `ClosedContourContainment`, `ampMax = NaN` |
| `nested_rings_pit` | flat 2/0, loops 2, merge shallow 2 | 1 pit candidate, `ClosedContourContainment` |
| `ambiguous_ring` | flat 0/0, loops 1, merge 0/0 | 1 unknown, `Ambiguous`, no extremum |
| `flat_shelf` | all 0 | 0 objects (DEPARE alone proposes nothing) |
| `partial_bend` | all 0 | 0 objects |
| `partial_bend_with_sounding` | all 0 | 0 objects: a 12 m mark cannot anchor a bank across an open 10 m bend |
| `slope_bend_shallow` / `slope_bend_deep` | all 0 | 0 objects (slope shoulder, not a bank/pit) |
| `u_ring_hidden_shallowest` | flat pit 2, loops 1, merge shallow 1 | 1 bank anchored 2 m (ring 10) + 1 weak pocket pit candidate |
| `u_ring_conflicting_soundings` | lifts 2, loops 1 | 1 unknown `Ambiguous`, no extremum |
| `parent_ring_with_sounding` | loops 2, merge deep 2 / shallow 1 | 2 banks anchored 3 m (ring 10) and 4 m (ring 5) |
| `pit_amplitude_bracket` | flat pit 2, loops 2, merge deep 1 / shallow 2 | 1 pit candidate, `ampMax = 10` |
| `bank_amplitude_bracket` | flat 0/2, loops 4, merge deep 2 | 1 bank candidate, `ampMax = NaN` |
| `drying_ring` | flat 0/2, loops 2, merge deep 2 | 1 `DryingShoal` candidate, no extremum |
| `drying_ring_land` | same (LAND does not enter the TIN) | 1 `Island` candidate, no extremum |
| `nest_contradicts_sounding` | loops 2, merge deep 2 | 1 unknown `Ambiguous`, no extremum |
| `pit_in_shelf` | flat 0/0, loops 2, merge shallow 2 | 1 pit anchored 14 m (ring 10) |
| `bank_on_slope` | flat 0/0, loops 1, merge deep 2 | 1 bank anchored 3 m (ring 5) |
| `bank_in_channel` | flat 0/0, loops 1, merge deep 2 | 1 bank anchored 7 m (ring 10) |
| `curved_basin` | flat 0/0, loops 1, merge 0/0 | 1 pit anchored 14 m (ring 10) |
| `channel_through_trench` | flat 0/0, loops 0, merge deep 1 / shallow 2 | 0 anchored; 2 `GeometryOnly` candidates |
| demo bank+pit | loops 2 | 2 anchored (1 bank, 1 pit) |
| real `enc_us5ny1cm_sub` | flat pit 68 / bank 23, lifts 0, loops 3, merge 4/3 | 7 objects (2 bank, 5 pit): 3 anchored, 4 candidates |
| real `enc_us5ny1cm_wall_sub` | flat pit 20 / bank 16, lifts 0, loops 0, merge 8/16 | 10 objects (3 bank, 7 pit): 5 anchored, 5 candidates |

Positive recall is 1/1 on the four closed-loop positives (`bank_ring`, `pit_ring`, `pit_in_shelf`,
`curved_basin`) plus `bank_on_slope`, `bank_in_channel` and the demo pair. Negative controls
(`flat_shelf`, `partial_bend`, `partial_bend_with_sounding`, `slope_bend_*`) return zero objects;
`channel_through_trench` returns only unanchored geometry-only candidates. The ambiguous scenes
return no confident extrema. The real-chart rows record counts only; without independent object
truth they are not a recall claim. Of the 9 anchored real-chart objects of the first implementation,
6 had anchors outside their object's own support (all 5 wall-sub anchors sat on ring-less 1-3 face
objects) and sounding 20 anchored two objects at once; after the first fix 3 anchors remained. The
second review round (§9) raises that to 3 anchors on `sub` and 5 on `wall_sub`, each inside its own
support with a sign consistent with its object level.

### 6. Limitations / remaining work

- Whole-chart timing is now measured (§10): all 27 `data/enc/crossband` charts finish, the slowest
  (NO3B1208, 7712 raw objects before the rules) in 34.5 s and AU439145 in 19.6 s. Loop-sounding
  assignment is O(loops x soundings x ring length) with a bbox reject; it is not the bottleneck.
- v12 comparison is limited to the published defects in #226/#234 (closure definition, bank false
  positives, pit edge cases). The prototype lives in `tmp/` and is not part of the C++ contract; the
  reused mechanisms are containment/closure and shoal-bias, not its thresholds.
- A lone ring stays `Unknown` by design; equal-level nested rings (holes) have no island/hole semantics.
- `ampMax` is a chart-completeness bracket from the nearest contour level on the extremum side, not a
  survey-uncertainty bound. A measured anchor can exceed it when the chart has a partial contour in
  between; the measured value then replaces the bracket.
- Ring records exist for leaves and for rings that own soundings. An enclosing ring with no soundings
  of its own is sign evidence only and has no record of its own.
- Drying/island classification reads `LAND` and coastline walls. A ring at the drying line is a
  drying shoal only with shallow-side evidence, an island only with charted land, a pool (pit) with
  deep-side evidence, `Ambiguous` with contradictory soundings and `Unknown` with no evidence.
  DEPARE is not used as land truth.
- `pointInLoop` has unspecified boundary behavior, so a sounding exactly on a ring edge may be excluded
  by containment; fixtures keep anchors strictly inside.
- Merge-tree persistence ranks and rejects branches but is not exported as an amplitude. A branch that
  attaches to a ring object votes on kind only.
- Partial contour wraps contribute only through merge-tree support faces; no axial ridge/thalweg object
  (that belongs to #118) and no compartment relation (#119).
- `visibleExtremumSoundings` still offers an optional ring restriction for the per-face API; object
  detection deliberately does not use it for rings because containment, not seed visibility, decides
  membership. Ring-less anchors are the first sounding of the ordered admissible list that lies in
  the object's support; the 3x-scale radius still caps locality, so a support longer than that cap
  could in principle hide a sounding at its far end.
- No product surface use (#252) and no classifier/model-layer rendering (#253).
- The gate PNG is gitignored by repository policy; regenerate it with `scripts/regen_gates.sh 251`.

### 7. Reproduction

```sh
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON
cmake --build build/debug --target leadline_tests landform_object_probe
./build/debug/leadline_tests                       # 666 tests, 0 failed
./build/debug/landform_object_probe                # demo records
./build/debug/landform_object_probe --gate | python3 tools/plot_landform_objects.py gates/251_landform_objects.png
./build/debug/landform_object_probe --chart tests/fixtures/real/enc_us5ny1cm_sub.chart
scripts/lint.sh src/geomorph/landform_objects.h src/geomorph/landform_objects.cpp \
  src/geomorph/bank_pit.h src/geomorph/bank_pit.cpp tests/landform_objects_test.cpp \
  tools/landform_object_probe.cpp
```

### 8. Adversarial review fixes (2026-12-23)

An independent review ran adversarial scenes through `landform_object_probe`. All numbered findings
were reproduced here and fixed; the scenes are copied into `tests/fixtures/synthetic/landform/` and
pinned by tests.

| # | Finding | Verdict and cause fix |
|---|---|---|
| 1 | Concave U bank lost its 2 m mark; anchored at 5 m | Fixed. Ring objects take the loop's own soundings (`assignLoopSoundings`), so seed visibility can no longer discard a mark inside the ring. |
| 2 | Same U ring with 5 m and 15 m reported as an anchored bank | Fixed. A ring whose soundings straddle its level is a sign conflict: `Ambiguous`, no extremum. |
| 3 | `ampMax` was `|outer level - ring level|` or merge persistence | Fixed. `ampMax` is the nearest charted level on the extremum side of the ring level, `NaN` if none. Merge persistence is no longer stored there. |
| 4 | One sounding anchored two objects; anchors outside the support | Fixed. Ring-less anchors must lie in the object's faces; one sounding anchors at most one object (tightest support wins). |
| 5 | Nesting contradicting a sounding silently preferred the sounding | Fixed. Sounding sign vs enclosing-ring sign is a conflict: `Ambiguous`, no extremum. |
| 6 | Enclosing ring with its own sounding dropped once it had a child | Fixed. Every ring that owns soundings is an object; the 10 m ring keeps its 3 m mark. |
| 7 | A 0 m ring inside a 10 m ring reported as a submerged bank | Fixed. A ring at or above the drying line is `Island` (charted land/coastline inside) or `DryingShoal`, kept explicitly. |
| 8 | Ticket fixtures missing from tests; partial bend had no sounding | Fixed. `pit_in_shelf`, `bank_on_slope`, `bank_in_channel`, `curved_basin`, `channel_through_trench` and `partial_bend_with_sounding` are fixtures with tests. |

Also fixed on the way: a merge-tree branch whose core touches the hull or a wall could still attach
to a ring object and vote on its kind; the boundary test now applies before both the attached and the
standalone path.

### 9. Second review round (2026-12-23)

A repeat review confirmed all eight first-round findings fixed (672 tests, 0 failed) and reproduced
two more defects with `landform_object_probe`. Both are fixed here; the review scenes are copied into
`tests/fixtures/synthetic/landform/` (`two_peaks_near`, `two_peaks_far`, `two_pits_near`,
`pool_in_drying_flat`) and pinned by tests.

| # | Finding | Verdict and cause fix |
|---|---|---|
| 9 | A ring-less object lost its own measured anchor when a more extreme sounding lay nearby: `visibleExtremumSoundings` picked the global shoal-bias winner within 3x scale and `keepSupportedClaims` rejected it only afterwards for lying outside the object's faces, so the peak inside the support was never considered | Fixed. `visibleSoundingsByExtremeness` returns every admissible sounding ordered by extremeness; object detection filters that list by the object's own support before taking the anchor. `keepSupportedClaims` is removed. |
| 10 | Every closed ring at level <= 0 became `DryingShoal`/`Island`, even when the water inside was deeper: a 0 m ring around a 3 m sounding was a drying shoal and the 3 m mark was dropped | Fixed. `classifyDryingLine` reads the sign evidence first: deep evidence leaves the ring a pool (pit, anchored by its 3 m mark), shallow evidence keeps the island/drying-shoal verdict, contradictory evidence is `Ambiguous`, and a bare ring with no evidence stays an `Unknown` ring candidate. |

Measured with the probe:

| Scene | Before | After |
|---|---|---|
| `two_peaks_near` (3 m and 5 m peaks, 20 m floor) | bank candidate, no extremum | bank anchored 5 m, amp 15 |
| `two_peaks_far` (control) | bank anchored 5 m | unchanged |
| `two_pits_near` (40 m and 35 m pits) | pit candidate, no extremum | pit anchored 35 m, amp 15 |
| `pool_in_drying_flat` (0 m ring, 3 m inside, -1 m outside) | `DryingShoal`, 3 m mark dropped | pit anchored 3 m |

Real charts after the change: `sub` 3 anchored / 4 candidates, `wall_sub` 5 anchored / 5 candidates.
Each new anchor is a sounding inside its object's faces (the test checks uniqueness and support) with
a depth on the object's side of its level: `sub` soundings 24 (11.8 m in a 8.7 m pit), 19 (7.3 m in a
10 m bank); `wall_sub` the same two plus 11 (15.8 m in a 12.5 m pit). No previously anchored object
lost its anchor.

### 10. Third round: whole-chart runs (2026-12-23)

Correction to §9: the counts there (`sub` 3 anchored / 4 candidates, `wall_sub` 5 anchored / 5
candidates) and its claim "no previously anchored object lost its anchor" hold only for the second
review's rules. The whole-chart rules below do drop ring-less merge extrema whose saddle is a contour
chord, and they change those two rows again (§10, end).

Until this round #251 was measured on constructed scenes and two small chart cut-outs. The first runs
on whole charts showed that the record list was not usable. The rules below were adopted from the
ticket and `GEOMORPH_PRINCIPLES`, not from a size threshold; each has a constructed scene and a test.

| # | Symptom on whole charts | Cause | Rule adopted |
|---|---|---|---|
| 1 | AU5HIN01 1163 objects / 349 soundings, 1094 of them `PartialContourOrFlatPocket` candidates; US5BALAD 548; GR4APP12 2916. Bank and pit alternate along every isobath at its bends | Every connected flat pocket became an object. A bend of an isobath is triangulated with a flat triangle whose rim is the same contour on two sides; `floodFlatClass` then reads the two sides and calls it a bank or a pit | A flat pocket is support, not an object. It is emitted only when a ring, a merge branch, a measured sounding or a wall already made the object more than a pocket; otherwise it is dropped and counted as `weakPockets` (ticket: an isolated flat face "must not create a full extremum object by itself") |
| 2 | AU5HIN01 anchored "banks" at -1.5, -1.6, -1.7, -1.8 m | The drying-line rule ran only for objects with a ring | The drying rule now covers ring-less objects: a record at level <= 0 is drying ground unless it is a deep with a submerged floor or an unmeasured deep. Ring-less drying records are `DryingShoal` (only a ring can enclose land, so never `Island`), with their measured sounding kept. Pits are checked by the same rule: a pool with a submerged floor stays a pit, a pit whose floor dries becomes drying ground |
| 3 | AU5HIN01 river: ~20 anchored pits (3.0, 3.6, 3.2, 3.4 m), roughly one per sounding | Each pool of the creek was closed in the merge tree by flat triangles of the 0 m contour spanning the channel; the saddle was a chord of the triangulated bank contour, not the bed | A merge branch is an object only when its saddle is measured: at least one rim face, and no rim face that is a contour chord (flat, with all three vertices on charted isobaths). A branch whose rim is a chord is the deeper side of that isobath or a bend, not a closed depression; it is counted as `weakBranches`. A branch born at or above the drying line is kept and labelled as drying ground. Pools with a measured sill (e.g. 6.9 m in a 5 m channel) stay objects |

The saddle rule also rejects the deeper side of a slope on a winding isobath (the merge at the 5 m
contour) and keeps a flat seabed of soundings (a flat face of soundings is a real flat, not a chord).

Before/after on all 28 charts of `data/enc/crossband` (probe summary lines; every chart finishes,
slowest 34.5 s `NO3B1208`, 19.6 s `AU439145`):

| Chart | Objects before -> after | Bank before -> after | Pit before -> after |
|---|---:|---:|---:|
| AU5HIN01 | 1163 -> 61 | 557 -> 30 | 606 -> 25 |
| US5BALAD | 548 -> 67 | 292 -> 59 | 256 -> 8 |
| GR4APP12 | 2916 -> 69 | 1169 -> 63 | 1746 -> 5 |
| GR3CFQQK | 5247 -> 122 | 1951 -> 107 | 3296 -> 15 |
| AU439145 | 5515 -> 335 | 2663 -> 250 | 2829 -> 62 |
| NO3B1208 | 7712 -> 645 | 3834 -> 411 | 3875 -> 231 |
| all 28 | 45928 -> 3271 | 21058 -> 2140 | 24785 -> 1012 |

Drying shoals rise from 32 to 66 (drying ground that used to be banks) and islands stay 23 (ring
objects only). The anchored counts also drop where the closure was a chord: `sub` from 7 objects
(2 bank, 5 pit, 3 anchored) to 6 (1 bank, 5 pit, 2 anchored), `wall_sub` from 10 (3 bank, 7 pit,
5 anchored) to 5 (0 bank, 5 pit, 4 anchored). The counts in §5 and §9 predate this round.

Gate: `scripts/regen_gates.sh 251` now writes `gates/251_landform_objects/demo.png` and, when a whole
chart is available (`LANDFORM_CHART`, default `data/enc/crossband/AU5HIN01.chart`),
`gates/251_landform_objects/real_<chart>.png`. `tools/plot_landform_objects.py` draws isobaths,
soundings, rings, anchors and the evidence/state label on real charts.


### 11. Fourth round: measured banks are not dropped (2026-12-23)

Review of `fb421de` on whole charts: defects 1 and 3 fixed, drying ground labelled correctly, earlier
review scenes still right. One required fix: `saddleSupported` treated banks and pits alike, so 32
anchored banks were lost; banks are safety-critical and must be preferentially preserved.

| # | Finding | Verdict and cause fix |
|---|---|---|
| 11 | Anchored banks dropped silently | Fixed. A rejected branch is no longer discarded before the anchor search. A bank is kept when its core's most extreme chart sounding is surrounded on every side by deeper water: the TIN star of that vertex (every edge-adjacent vertex) is the neighbourhood, so there is no radius and no depth threshold. The saddle chord rule still decides pits. |
| 12 | A rejected bank with no measured closure vanished into a counter | Fixed. When the crest is not surrounded on every side but still stands out among the soundings, it is an explicit weak record: `GeometryOnly`, `Candidate`, no extremum, `provenance.sounding` set. Otherwise the sounding id goes to `LandformObjectSet::weakSoundings` (sorted, unique), which is the recoverable list for #118/#252. |

The 32 anchored banks lost between `8fbcc12` and `fb421de`, by chart and sounding:

| Chart | Soundings | What each is |
|---|---|---|
| AU5HAS01 | 36, 6, 140 | drying ground (DryingShoal, kept) |
| AU5HIN01 | 142, 300, 42, 102, 240, 345 | drying ground (DryingShoal, kept) |
| AU439145 | 460, 2679 | real shoals: every TIN neighbour deeper |
| AU5HAS01 | 131 | real shoal |
| GR5QQK08 | 48 | real shoal |
| GR5V6K03 | 94 | real shoal |
| JP44MONC | 2494 | real shoal |
| JP54MONC | 710, 150, 104 | real shoals |
| JP54NC8H | 1262, 995, 1576 | real shoals |
| JP54NC8J | 332, 28 | real shoals |
| RU5NTL01 | 1981, 1275, 1680, 146 | real shoals |
| US3EC08M | 1607, 2373, 1577 | real shoals |
| US5BALAD | 337, 430 | real shoals (the two named in the review) |

None is an artefact: the 23 non-drying ones are all star-closed, and all 23 are banks again. US5BALAD
sounding 337 is near the chart edge; its star is closed inside the TIN and a chart edge cannot
contradict it, so it is kept (a bank errs to the safe side). The rescue also restores other
star-closed bank branches that `fb421de` had rejected: 2260 bank objects in total over the 28 charts.

Pits: the same star check was applied and gives no separation on the AU5HIN01 river. Every river pool
is a star maximum (measured: 20 of 20, `allClosed=1`), because each sounding is deeper than the banks
and the next sounding. Star closure therefore cannot tell a pool from the next undulation of a
channel, and pits are not rescued by it: a pit still needs a measured saddle. A pool deeper than the
bed on both sides has one and stays (AU5HIN01 keeps 6.6, 6.9 and 9.6 m pools); the string does not
return. Rejected pit soundings are in `weakSoundings` (AU5HIN01: 18).

Final counts over all 28 charts (`8fbcc12` -> now; `fb421de` in brackets): objects 45928 -> 3391
(3271), banks 21058 -> 2260 (2140), pits 24785 -> 1012 (1012), drying shoals + islands 55 -> 89 (89).
86 weak bank records carry a sounding; `weakSoundings` holds the rest.
