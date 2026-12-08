# #191 — derivative-aware height contract evidence

Audience: the author/orchestrator deciding what part of the Stage-4 height architecture can be integrated and what must remain open. This report is **not** a closure report and not a promotion claim. The controlled blind-pocket gate passes, and the exact GR3 causal separation now explains why canonical was stuck; broad corpus evidence is still absent.

## Current status

#191 remains open in `backlog/new/`. Current measured state:

1. The closed blind-pocket topology bootstrap works. Canonical has interior degrees of freedom in the synthetic blind ring and leaves the artificial shelf.
2. Canonical inserted-node heights are solved by the derivative-aware tension spline on the scheduler topology; topology/evidence bits are preserved in the audit.
3. Exact GR3CFQQK causal controls show that the remaining broad-depression failure was not one cause:
   - topology budget is necessary;
   - resolution-only topology allocation is insufficient;
   - shape-bearing height evidence is necessary;
   - the already existing sounding-calibrated Dean strip-profile evidence was the missing product wiring;
   - the tension solve adds further propagation/smoothing on top of it.
4. Final canonical now recovers 48.0% of the mean naive deficit in the exact GR3 deep-profile window, compared with 1.8% before the topology/evidence repair and 40.0% for dense tension on the same single profile. This is strong local causal evidence, not corpus/promotion evidence.

No broad corpus was run. No surface-registry flip, #170 decision, or #172 closure was made.

## Reproduce the current diagnostics

```bash
cmake --build build/debug -- -j4
( cd build/debug && ctest --output-on-failure )
backlog/glm/derivative_height_contract/run_blind_pit_probe.sh
backlog/glm/derivative_height_contract/run_gr3_ring_diagnostic.sh
backlog/glm/derivative_height_contract/run_gr3_allocation_diagnostic.sh

cmake --build build/release --target headline_stage4 -- -j4
./build/release/headline_stage4 --chart data/enc/crossband/GR3CFQQK.chart \
  --truth-chart data/enc/crossband/GR5QQK01.chart \
  --out backlog/glm/derivative_height_contract/gr3_headline/budget_ablation/canonical-final.rows \
  --label canonical-final --surface canonical
```

The exact ablation commands differ only in `--sched-budget`, `--sched-profile` / `--no-sched-profile`, and the diagnostic `--surface canonicaltopo` control. Rows and the causal figure are in `gr3_headline/budget_ablation/`.

Do not run `corpus_191_gr3.sh` as current validation: its archived outputs predate the wall correction, canonical rewiring, pocket bootstrap, and strip-profile/budget repair.

## Measured zero-candidate mechanism

Artifact: `blind_pit_scheduler_zero_prebootstrap.out`.

Before the topology bootstrap, instrumentation inside the blind ring showed:

```text
SCHEDZERO faces=68 flat=68 coarse_flat=68 coarse_candidatepath=0 \
  ear_nopolarity=68 ear_candidatepath=0 audit_inside=40 generated_inside=0 \
  inserted_inside=0 rejected_inside=0 inserted=1024 pending=272 pocket_seeds=0
```

This verifies the mechanism rather than relying on inference:

- all 68 interior faces were flat because every interior vertex was at the same ring depth;
- `proposeCoarse` stopped at `flat_face`;
- `proposeEar` could not infer polarity (`no_polarity`) because equal-depth interior neighbours gave no direction and the constrained contour edge blocked visibility to the exterior slope;
- the scheduler generated zero candidates inside the ring.

## Closed-pocket topology bootstrap

The bootstrap is in the insertion scheduler, not in truth validation or fixture code:

- `ChartEvidence` scans the initial chart TIN once and exposes closed-pocket seeds through `closedPocketSeeds()`;
- rings are found with the same `diagnoseClosedContourRings` detector used by height guidance, with `originalNodeCount = input.nodes.size()` so the applicable case is exactly a geometrically acceptable ring containing no initial free vertices;
- seeds are deterministic integer centroids of initial mesh faces strictly inside the ring, first the ring-centroid-containing face and then other ring faces ordered by descending circumradius;
- spacing derives from ring width; at most seven seeds per ring are admitted;
- no fixture coordinates, hidden truth, raster depth grid, floating predicates, or mutation of originals are used;
- initial seed heights use the shared continuation helper `closedContourContinuationDepth`;
- final canonical heights are solved by the derivative-aware tension spline on the scheduler topology.

## Blind-pit gate

Figure: `blind_pit_cross_section.png`; rows: `blind_pit_cross_section.csv`; metrics: `blind_pit_metrics.txt`; full output: `blind_pit_probe.out`.

| surface | interior samples at shelf | maximum reconstructed depth | hidden centre truth | recovered fraction |
|---|---:|---:|---:|---:|
| naive | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| canonical | 0/31 | 10.7960 m | 12.1631 m | 0.368 |
| strip | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| tension | 0/31 | 10.6752 m | 12.1631 m | 0.312 |

Final canonical detail in the probe:

```text
inserted 1252: coarse-topo 1240, hormann-topo 5, pocket-topo 7,
tension-heights nonP1 1222/1252, coplanar-p1 30, closedct 1/7,
clamps 0/0, wall zero-datum 0/0, height-src dean 112/coarse-p1 1128/hormann 5/closed-pocket 7
RINGDIAG canonical level=10.0 centroid_world_m=780.0,408.0 interior=0/0 free=7 guided=7 reject=accepted
```

The blind-pocket gate therefore remains green after the strip-profile/budget repair.

## Canonical product architecture now implemented

The registry still selects `canonical` by default; no surface-registry flip was made. Inside that selection:

- the insertion scheduler supplies topology/scaffolding;
- closed-pocket seeds cover evidence-free blind rings;
- coarse spanning candidates use the existing Dean strip-profile height/benefit evidence, calibrated from adjacent source contour rungs, strip width, and cartographic soundings through Shepard IDW;
- the scheduler default budget is 4096, the smallest tested budget that places evidence-bearing insertions in the source-visible GR3 depression region;
- `solveCanonicalProductHeights` runs the tensioned continuous-curvature spline on that same mesh;
- scheduler topology evidence bits are merged back into the final height evidence rather than being overwritten by the spline audit;
- the audit now separates `kDeanStripProfile`, coarse P1 scaffolding, Hörmann strip, closed-contour derivative, tension spline, and final coplanar/P1 outcomes;
- raw topology remains available only as the diagnostic non-registry `canonicaltopo` control for measurement tools.

Final exact GR3 canonical detail:

```text
inserted 4096: coarse-topo 4060, hormann-topo 32, pocket-topo 4,
tension-heights nonP1 4077/4096, coplanar-p1 19, closedct 1/4,
clamps 43/1, wall zero-datum 15535/15535,
height-src dean 4060/coarse-p1 0/hormann 32/closed-pocket 4
```

`coarse-p1 0` means every inserted coarse candidate in this run carried nonzero strip-profile benefit. It does not mean P1 resolution can never occur on other charts.

## Wall-depth contract

Under the 2026-12-09 author decision, geometry must not infer wall type from water on two sides. Until #192 carries wall type in the chart format, untyped ENC/COALNE `WALL` nodes in surface paths are forced to coastline datum 0.

The architectural leak is explicitly **not** solved: `cdtInputFromChart` still creates wall nodes through a stub-depth protocol and callers still must remember resolution. #192 item 1 owns typed walls and single-point input repair.

## Exact GR3 ring diagnosis

Artifact: `gr3_ring_diagnostic.txt`.

The hidden 10 m reference is broad, not one blind depression ring: 284 stitched lines, 25 closed lines, 13 315 vertices, spanning essentially the whole chart bbox. Eight closed detector rings contain hidden-reference vertices; all reject as `interior_evidence`. Therefore the closed-pocket bootstrap alone was never expected to fix this feature. The correct next question was topology allocation and evidence-bearing-depression heights, which the causal ablation below answers.

## Exact GR3 causal separation

Primary artifact: `gr3_headline/budget_ablation/SUMMARY.md`; figure: `gr3_headline/budget_ablation/GR3CFQQK_causal_separation.png`; allocation probe outputs: `gr3_allocation_diagnostic.txt` and `gr3_allocation_diagnostic_profile.txt`.

The source-visible analysis region is a 1000 m capsule around two charted soundings verified at their source positions: 26.0 m at `(35340.4,51695.5)` and 34.0 m at `(36160.6,51665.8)` world metres. Nested 500 m/250 m capsules measure the depression core. Hidden truth is used only to score the already fixed profile rows, not to select pipeline inputs.

### Profile results

| row | heights | RMSE m | deep-window deficit recovery |
|---|---|---:|---:|
| canonical 1024, resolution-only allocation | tension | 5.0760 | 1.8% |
| canonical 4096, resolution-only allocation | tension | 4.6790 | 20.7% |
| canonical 8192/16384, resolution-only allocation | tension | 4.6671/4.6958 | 20.7%/19.8% |
| canonicaltopo 4096, no strip profile | raw topology | 5.1065 | -0.02% |
| canonicaltopo 4096, strip profile | raw topology | 4.5169 | 33.4% |
| canonical 1024, strip profile | tension | 5.1344 | 0.0% |
| canonical 4096, strip profile — final canonical | tension | 4.2372 | 48.0% |
| canonical 8192/16384, strip profile | tension | 4.2729/4.2949 | 45.1%/43.5% |
| dense tension reference | tension | 4.0933 | 40.0% |

At the maximum-truth sample (`truth=34.198 m`, `naive=20.000 m`), final canonical is 29.1085 m; raw strip-profile topology control is 27.0704 m; resolution-only canonical is 23.8165 m; topology without shape heights is 20.9924 m.

### Allocation measurements

Resolution-only inserted nodes in the source-visible capsule/core:

| budget | 1000 m capsule | 500 m core | 250 m core | mean face edge in capsule |
|---:|---:|---:|---:|---:|
| 1024 | 12 | 6 | 1 | 129.6 m |
| 4096 | 32 | 16 | 3 | 127.0 m |
| 8192 | 57 | 24 | 5 | 122.8 m |
| dense tension | 105 free | 48 free | 27 free | 115.4 m |

Strip-profile inserted nodes:

| budget | 1000 m capsule | 500 m core | 250 m core |
|---:|---:|---:|---:|
| 1024 | 0 | 0 | 0 |
| 4096 | 11 | 10 | 6 |
| 8192 | 36 | 21 | 7 |

Candidate generation is not absent inside the region. At resolution-only budget 8192 the capsule generated 572 coarse candidates, inserted 55, and rejected 87 for `spacing`; flat ears were dominated by `sounding_guard` rejections. Even after 8192 insertions, 435 final faces inside still diagnose as `coarse_candidate_path`. The problem is therefore not a simple “no candidates” failure. Resolution-only coarse candidates have zero isobath benefit and compete only by oversize ratio, so the scheduler lacks a reason to prefer the evidence-bearing depression over the rest of the chart.

Strip-profile evidence changes that contract: inside generated coarse candidates have median benefit 252.7 m², while inserted inside candidates have median benefit 3679.6 m². It also supplies non-coplanar initial heights. The raw topology control proves that this evidence itself recovers 33.4%; the tension solve raises the same topology to 48.0%.

### Causal conclusion

The smallest generic repair was to wire the already existing public source-evidence class into canonical rather than invent a truth-fitted depression filler:

- source evidence: adjacent charted contour rungs, strip width, cartographic soundings;
- public method: Dean (1991) power-law strip profile, locally calibrated by Shepard IDW;
- use in architecture: candidate benefit/allocation plus initial shape-bearing heights;
- final product heights: derivative-aware tension spline on the scheduler topology.

Budget 4096 is chosen as the smallest tested budget that reaches the source-visible depression region. It is not truth-tuned for the best score; larger budgets do not improve the exact profile and cost memory.

## Stale focused GR3 corpus evidence

The archived `corpus191/` numbers predate the wall correction, canonical rewiring, pocket bootstrap, and strip-profile/budget repair. They are historical only and must not be quoted as current product evidence.

## Validation on the final branch state

- Debug build: green.
- `(cd build/debug && ctest --output-on-failure)`: 2/2 suites passed; no failures.
- Blind-pit probe: green; canonical `shelf=0/31`, recovery 36.8%.
- Exact final canonical GR3 row regenerated after the final code state.
- GR3 allocation diagnostics regenerated in resolution-only and strip-profile modes.

Scoped lint (`clang-format`, `cppcheck`, `lizard`) on the touched C++ files: green.

## What remains open

1. Run controlled corpus evidence comparing final canonical against naive, resolution-only canonical, raw topology controls, and dense tension. This exact GR3 profile is causal evidence, not promotion evidence.
2. Review whether budget 4096 and the strip-profile evidence class hold up geographically rather than only in GR3.
3. Keep typed walls and the leaky stub-depth caller protocol in #192 item 1.
4. Do not flip the surface default, close #170/#172, or claim promotion from this single exact profile.
