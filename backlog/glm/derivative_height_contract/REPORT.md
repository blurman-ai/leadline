# #191 — derivative-aware height contract evidence

Audience: the author/orchestrator deciding what part of the Stage-4 height architecture can be integrated and what must remain open. This report is **not** a closure report and not a promotion claim. The controlled blind-pocket product path now works; the motivating broad GR3 depression remains essentially unshaped in `canonical`.

## Current status

#191 remains open in `backlog/new/`. Three facts now coexist:

1. The old zero-candidate blocker was measured and repaired generically for blind closed pockets: canonical now receives interior vertices there.
2. On the synthetic blind pit, the registered `canonical` product passes the non-shelf gate: `shelf=0/31`, maximum depth 10.7924 m, recovery 36.6% of the hidden centre depression.
3. On exact GR3CFQQK evidence, canonical still does **not** meaningfully reconstruct the motivating broad depression. That feature is evidence-bearing rather than a blind single-rung pocket, so the closed-pocket bootstrap correctly does not apply there. The remaining architecture problem is broader than the first blind-ring blocker.

No broad corpus was run. No default flip, #170 decision, or #172 closure was made.

## Reproduce the current diagnostics

```bash
cmake --build build/debug -- -j4
( cd build/debug && ctest --output-on-failure )
backlog/glm/derivative_height_contract/run_blind_pit_probe.sh
backlog/glm/derivative_height_contract/run_gr3_ring_diagnostic.sh

cmake --build build/release --target headline_stage4 -- -j4
./build/release/headline_stage4 --chart data/enc/crossband/GR3CFQQK.chart \
  --truth-chart data/enc/crossband/GR5QQK01.chart \
  --out backlog/glm/derivative_height_contract/gr3_headline/GR3CFQQK.canonical.rows \
  --label GR3CFQQK-canonical --surface canonical
./build/release/headline_stage4 --chart data/enc/crossband/GR3CFQQK.chart \
  --truth-chart data/enc/crossband/GR5QQK01.chart \
  --out backlog/glm/derivative_height_contract/gr3_headline/GR3CFQQK.tension.rows \
  --label GR3CFQQK-tension --surface tension
python3 tools/plot_headline_stage4.py \
  --case canonical=backlog/glm/derivative_height_contract/gr3_headline/GR3CFQQK.canonical.rows \
  --case tension=backlog/glm/derivative_height_contract/gr3_headline/GR3CFQQK.tension.rows \
  --out backlog/glm/derivative_height_contract/gr3_headline/GR3CFQQK_headline.png
```

Do not run `corpus_191_gr3.sh` as current validation: its archived outputs predate the wall correction, canonical height rewiring, and pocket bootstrap.

## Measured zero-candidate mechanism

Artifact: `blind_pit_scheduler_zero_prebootstrap.out`.

Before the topology bootstrap, instrumentation inside the blind ring showed:

```text
SCHEDZERO faces=68 flat=68 coarse_flat=68 coarse_candidatepath=0 \
  ear_nopolarity=68 ear_candidatepath=0 audit_inside=40 generated_inside=0 \
  inserted_inside=0 rejected_inside=0 inserted=1024 pending=272 pocket_seeds=0
```

This verifies the author’s mechanism rather than relying on inference:

- all 68 interior faces are flat because every interior vertex is at the same ring depth;
- `proposeCoarse` reaches the flat-face rejection (`coarse_flat=68`) and never reaches candidate path;
- `proposeEar` reaches the free-edge path but cannot infer polarity (`ear_nopolarity=68`); equal-depth interior neighbours provide no evidence direction, while the constrained contour edge blocks direct visibility to the exterior slope;
- the scheduler audit sees original contour/ring topology (`audit_inside=40`) but generates zero candidates (`generated_inside=0`), so this was a no-source topology failure, not a validation rejection.

## Closed-pocket topology bootstrap

The bootstrap is in the insertion scheduler, not in truth validation or fixture code:

- `ChartEvidence` scans the initial chart TIN once and exposes closed-pocket seeds lazily through `closedPocketSeeds()`;
- candidate rings are found with the same `diagnoseClosedContourRings` detector used by height guidance, with `originalNodeCount = input.nodes.size()` so the applicable case is exactly a geometrically acceptable ring containing no initial free vertices;
- seeds are deterministic integer centroids of initial mesh faces strictly inside the ring, first the ring-centroid-containing face and then other ring faces ordered by descending circumradius;
- spacing derives from ring width (`0.15 * width`, clamped to `[mean edge, width/2]`); at most seven seeds per ring are admitted;
- no fixture coordinates, hidden truth, raster depth grid, floating predicates, or mutation of originals are used;
- initial proposed seed heights use the shared public continuation helper `closedContourContinuationDepth(level, slopeOut, distanceInM, radiusM)`, the same formula as closed-contour height evidence;
- in the registered canonical product path those proposed heights are only bootstrap targets: final inserted-node heights are solved by the derivative-aware tension spline on the scheduler topology.

The detector boundary is deliberately conservative: a ring with chart evidence inside is rejected before free-node counting and receives no bootstrap. That is why broad real features with interior evidence are outside this mechanism.

## Blind-pit gate after bootstrap

Figure: `blind_pit_cross_section.png`; rows: `blind_pit_cross_section.csv`; metrics: `blind_pit_metrics.txt`; full probe output: `blind_pit_probe.out`.

| surface | interior samples at shelf | maximum reconstructed depth | hidden centre truth | recovered fraction |
|---|---:|---:|---:|---:|
| naive | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| canonical | 0/31 | 10.7924 m | 12.1631 m | 0.366 |
| strip | 31/31 | 10.0000 m | 12.1631 m | 0.000 |
| tension | 0/31 | 10.6752 m | 12.1631 m | 0.312 |

Canonical detail in the final probe:

```text
inserted 1024: coarse-topo 1012, hormann-topo 5, pocket-topo 7,
tension-heights nonP1 997/1024, coplanar-p1 27, closedct 1/7,
clamps 0/0, wall zero-datum 0/0
RINGDIAG canonical level=10.0 centroid_world_m=780.0,408.0 interior=0/0 free=7 guided=7 reject=accepted
```

The seven `BOOTSEED` rows are evidence-derived. The first is the exact integer centroid at `(780,408)` in the fixture because that happens to be the initial face/ring centroid; it is not supplied as a fixture constant. Representative cross-section rows deepen inward and shallow symmetrically outward. Canonical now passes the controlled gate more strongly than the dense tension control on maximum depth/recovery fraction (36.6% vs 31.2%), though both remain partial reconstructions of the hidden pit.

The regression `insert_scheduler_bootstraps_closed_blind_pocket_topology` covers the scheduler contract, and `verif_blind_pit_canonical_heights_use_tension_evidence` covers the canonical product wiring. Existing recoverable-fixture tests remain unchanged.

## Canonical product wiring

The registry still selects `canonical` by default; no default flip was made. Inside that selection:

- the insertion scheduler supplies topology/scaffolding;
- `solveCanonicalProductHeights` runs the existing tensioned continuous-curvature spline height solve on that same mesh;
- height evidence bits and tension audit counts propagate into the registered `SurfaceBuild`;
- raw scheduler surfaces remain available to validation controls (`coarseonly` / ears-only ablations), so geometry-only controls do not silently become the product height solve;
- the crossband holdout path uses the same product height solve for canonical rather than measuring a different surface under the same name.

This is real product rewiring, but not closure of the ticket because it does not solve the broad GR3 artifact.

## Wall-depth contract

Under the 2026-12-09 author decision, geometry must not infer wall type from water on two sides. The previous two-sided-copy heuristic has been removed. Until #192 carries wall type in the chart format, untyped ENC/COALNE `WALL` nodes in surface paths are forced to coastline datum 0; `resolveWallNodeDepth` returns zero copied nodes by construction.

The architectural leak is explicitly **not** solved: `cdtInputFromChart` still creates wall nodes through a stub-depth protocol and callers still must remember resolution. #192 item 1 owns typed walls and single-point input repair.

Current regressions:

- `wall_depth_untyped_walls_stay_at_zero_datum`
- `wall_depth_empty_dry_side_stays_at_zero_datum`
- `densify_surface_tension_keeps_untyped_wall_at_zero`
- `densify_surface_tension_keeps_empty_dry_wall_side_at_zero`

## Exact GR3CFQQK ring diagnosis

Artifact: `gr3_ring_diagnostic.txt`; reproducible by `run_gr3_ring_diagnostic.sh` / `gr3_ring_diagnostic.cpp`.

The probe reproduces the exact benchmark setup relevant to the hidden-rung measurement: `widestHoldoutLevel` selects the 10 m rung, `holdOutLevel` removes it, and the diagnostic scans the exact ODT free-node mesh used by tension.

```text
holdout=10.0 ref_lines=284 ref_closed_lines=25 ref_vertices=13315
ref_centroid_world_m=35664.3,55356.7
ref_bbox_world_m=0.0,0.0..87721.4,111320.0
originals=57373 free=33630 wall_zero=15829/15829 closedct=1/1 rings=90
```

Direct diagnosis:

- the hidden 10 m reference is broad, not one blind depression ring: 284 stitched lines, 25 closed lines, 13 315 vertices, spanning essentially the whole chart bbox;
- eight closed detector rings contain hidden-reference vertices; all eight reject as `interior_evidence`;
- several of those rings contain qualifying free vertices, so GR3 is not generally the old no-free-node failure;
- the only accepted ring contains zero hidden-reference vertices, so archived `closedct 1/1` did not prove value on the actual depression.

## Exact GR3CFQQK headline/profile comparison after #193

Directory: `gr3_headline/`. Figure: `GR3CFQQK_headline.png`; measured summary: `SUMMARY.md`; rows: `GR3CFQQK.canonical.rows` and `GR3CFQQK.tension.rows`.

Both exact runs now take about 25 s rather than the pre-#193 tens of minutes. `canonical` includes pocket bootstrap activity (`pocket-topo 11`, `closedct 2/11`) somewhere on the chart, but not in the broad evidence-bearing depression.

| surface | product nodes/segments | profile RMSE | deep-window deficit recovery |
|---|---:|---:|---:|
| canonical | 71189/16449 | 5.0760 m | 0.018 |
| tension | 102005/17623 | 4.0933 m | 0.400 |

Naive RMSE on the same rows is 5.1344 m. In the profile window `s=3.9–4.45 km`, the mean naive deficit below truth is 11.409 m. Canonical reduces only 1.8% of that mean deficit; at the maximum-truth sample (`s=4078.6 m`, truth 34.198 m) canonical is 20.761 m versus naive 20.000 m. Dense tension reaches 25.533 m there and recovers 40.0% of the mean deficit, but that is one exact profile/case and is not promotion evidence.

Conclusion: the motivating GR3 artifact is **not fixed in canonical**. The topology bootstrap fixed the controlled blind-pocket class; it does not address broad evidence-bearing depressions. Whether the remaining gap is primarily canonical’s 1024-node topology budget/misallocation versus dense tension’s 31 840 free nodes, the strict evidence-free ring applicability rule, or another height-evidence class is the next architecture question. This report does not claim to have separated those causes.

The shared plotting legend still says `product (canonical)` for the blue product series; row labels and each row file’s `META surface=` distinguish canonical and tension. This is a plotting-label limitation, not mixed pipeline data.

## Stale focused GR3 corpus evidence

The archived `corpus191/` run had 10/10 cells completed and produced these headline numbers before the final wall, canonical, and bootstrap corrections:

| variant | shape ratio to naive | shape ratio to coarseonly | caveat |
|---|---:|---:|---|
| canonical | 0.9985 | 1.0000 | old raw coplanar-P1 canonical, not current product wiring |
| coarseonly | 0.9985 | 1.0000 | raw geometry-only control |
| tensiongeom | 0.9875 | 0.9890 | same tension mesh/PDE, closed-contour weight 0 |
| tension | 0.9871 | 0.9886 | only 0.0004 over tensiongeom, and the single accepted ring is unrelated to the hidden reference |

These figures must not be quoted as current product evidence. They remain only to preserve the measurement trail.

## Validation on the final branch state

- Debug build: green.
- `(cd build/debug && ctest --output-on-failure)`: 2/2 suites passed; `leadline_tests` passed in 155.2 s; no failures.
- Scoped `scripts/lint.sh` over the changed C++ files: clang-format, cppcheck, and lizard green.
- Blind-pit probe regenerated after the final seed-centroid correction.
- Exact GR3 headline/profile rows and figure regenerated after integration of #193.

## What remains open

1. Diagnose and repair the broad evidence-bearing depression class exemplified by GR3. It is not covered by evidence-free closed pockets. The smallest next topology question is whether canonical’s fixed 1024-insertion budget/starvation prevents the already-wired spline from using available interior evidence; do not assume that is the only cause.
2. Add a current geometry-only control to exact GR3 evidence if corpus comparison is required; `headline_stage4` currently registers only product surfaces, while `tensiongeom` exists only in benchmark harness plumbing.
3. Leave typed walls and the leaky stub-depth caller protocol to #192 item 1; do not deepen that leak here.
4. Do not run broad corpora or flip defaults. #170 and #172 remain external decisions.

## Budget ablation update

See `gr3_headline/budget_ablation/SUMMARY.md`. Budget is causal but not sufficient: canonical recovery rises from 1.8% at 1024 insertions to 20.7% at 4096 and plateaus at 8192, while identical 8192 topology with P1 heights recovers nothing. Thus both topology resolution and derivative heights are necessary; the remaining tension gap requires spatial allocation instrumentation and/or a separate evidence-bearing-depression mechanism.
