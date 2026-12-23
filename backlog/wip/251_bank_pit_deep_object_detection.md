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

- [ ] A deterministic C++ probe/API emits bank/pit objects with geometry, extremum anchor if any, evidence class, amplitude bounds, confidence and source provenance.
- [ ] Positive fixtures detect the intended object; negative fixtures above produce no spurious object or a measured explicit weak candidate, not a confident extremum.
- [ ] Geometry-only closed-contour candidates are represented without invented depth/amplitude.
- [ ] Wall-adjacent false-pocket behaviour is tested and either fixed at the object model level or documented as a measured rejection.
- [ ] Results table compares object recall/false positives on the open synthetic fixtures before/after the consolidation.
- [ ] Gate render shows object rings/regions, extremum anchors and evidence class on at least one synthetic bank and one synthetic pit.
- [ ] Terminology updates go to `GLOSSARY.md`; nontrivial public methods used are cited in `DECISIONS.md` when implemented.
- [ ] `ctest` green; `scripts/lint.sh` clean for touched files.

## Do NOT

No surface modification, insertion, lift/dome application or depth target writing in this ticket. No rasterization of real charts. No DEPARE-membership scoring as object truth. No direct port of the frozen Python classifier as a black box. Do not call a geometry-only candidate “confirmed”.
