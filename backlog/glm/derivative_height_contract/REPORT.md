# #191 — derivative-aware height contract evidence

Audience: the author/orchestrator deciding what part of the Stage-4 height architecture can be integrated and what must remain open. This report is **not** a closure report and not a promotion claim. The controlled blind-pocket gate passes, the exact GR3 causal separation explains why canonical was stuck, and the frozen crossband corpus (17 pairs x 6 variants, 102/102 cells, 0 failures) now supplies the controlled comparison. The corpus result is mixed-positive, not a promotion case: see the corpus section.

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

5. The frozen crossband corpus ran completely (102/102 cells, 0 failures): final canonical is the only variant passing the frozen shape-first verdict rule on the holdout file, but the frozen split reuses tuned-region coarse charts, so this is necessary-but-not-independent evidence. The promotion decision remains with #170/#161 and was not made.

No surface-registry flip, #170 decision, or #172 closure was made.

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


## Controlled crossband corpus (102/102 cells, 0 failures)

Harness: `corpus_191_controls.sh` over the frozen #170/#167 corpus (`backlog/glm/tension_gate/corpus_full.txt`, 5 tune + 12 holdout pairs), frozen summarizer `summarize_corpus_154.py`. All cells `--densify-max-depth 0`, memory cap 6000 MB. Artifacts: `corpus191_controls/` (per-cell `.txt`/`.plot.gz`/`.records.tsv.gz`, `summary_tune.md`, `summary_holdout.md`, `summary_full.md`, `ANALYSIS.md`).

Variants (harness labels, not registry entries):

- `naive` — no-insertion baseline;
- `canonical` — final product default: budget 4096, strip-profile allocation, tension-solve heights;
- `canonicalres` — resolution-only scheduler topology (`--no-sched-profile`) with tension-solve heights;
- `canonicaltopo` — strip-profile scheduler topology with raw pre-solve candidate heights (diagnostic control);
- `canonicaltopores` — resolution-only topology with raw pre-solve heights;
- `tension` — dense tension reference.

### Verdict lines (frozen shape-first rule)

| variant | tune shape geomean | holdout shape geomean | holdout ci95 | holdout guard worst | rule |
|---|---:|---:|---|---:|---|
| canonicalres | 0.9630 | 0.9602 | [0.9094,1.0008] | 1.0198 | NOT MET |
| canonicaltopores | 0.9831 | 0.9827 | [0.9661,0.9989] | 1.0554 | NOT MET |
| canonicaltopo | 0.9846 | 0.9902 | [0.9642,1.0118] | 1.1039 | NOT MET |
| canonical | 0.9612 | 0.9594 | [0.9217,0.9927] | 1.0002 | **MET** |
| tension | 0.9155 | 0.9405 | [0.8488,1.0147] | 1.0022 | NOT MET |

### Independence caveat (load-bearing)

The frozen split reuses the same coarse charts in tune and holdout with different fine truth cells. GR3CFQQK is a development chart: budget 4096 and the strip-profile wiring were selected while looking at it. Only NO3B1208 and JP44MONC are region-separated holdout charts. On those two, final canonical shape ratios to naive are 0.9776 and 0.9325 (both better), guard ratios clean (1.0000/1.0000; JP44MONC guard unmeasured, overlap empty). Treat the holdout-file MET verdict as necessary-but-not-independent evidence, not as a promotion case.

### Causal decomposition (holdout shape geomean, ratio to naive, lower better)

1. Mesh resolution alone (`canonicaltopores` 0.9827): small effect.
2. Strip-profile allocation with raw pre-solve heights (`canonicaltopo` 0.9902): no shape gain by itself, and it **hurts the depth guard** — worst +10.4% on US3EC08M__US5BALAE; `canonicaltopores` worst +5.5% on the same pair. Raw strip-profile heights without the tension solve are not viable.
3. The tension height solve is the dominant shape term: `canonical` 0.9594 vs `canonicaltopo` 0.9902 (same topology); `canonicalres` 0.9602 vs `canonicaltopores` 0.9827. It also repairs the raw-height guard regressions: final canonical guard worst is 1.0002 across all measured holdout pairs, and 1.0000 on the same US3EC08M cell where raw topology hits 1.1039.
4. Strip-profile allocation vs resolution-only topology (both with tension solve): near-equal geomeans (0.9594 vs 0.9602) but canonical has the tighter interval (ci95 upper 0.9927 vs 1.0008), no guard regression on NO3B1208__NO5D1311 (1.0000 vs canonicalres 1.0198, just under the +2% tripwire), and far fewer bracket clamps corpus-wide (2218 vs 7729). The allocation repair is a robustness improvement, not a mean-score jump.
5. Dense tension reference is not a free win either: best mean shape (0.9405) but fails the frozen rule — shape regression +6.2% on AU439145, and on tune a +14.6% guard regression on US3EC08M__US5BALAD (affected stratum RMSE 1.078 -> 1.233 m, untouched 0.981 -> 1.127 m). Density alone does not solve the shape/guard trade-off.

### Visual gate (author review entry point)

Rendered review set: `corpus191_controls/crops/INDEX.md` — six representative pairs x two figures each
(plan + vertical section), all six variants in one fixed window per pair. Covers both region-separated
holdout regions (NO3B1208, JP44MONC), the strongest positive case (GR4APP12), and the worst
final-canonical regressions/risks (GR3CFQQK, AU439145, JP34NC8G guard worst). The exact GR3 causal figure
is `gr3_headline/budget_ablation/GR3CFQQK_causal_separation.png`; the blind-pocket gate figure is
`blind_pit_cross_section.png`. Rows for the renders were re-exported with `--plot-center` fixed at the
naive worst point per pair (`render_corpus_cells_191.sh`), because the bench default centres each crop on
the variant's own worst point, which makes cross-variant panels incomparable; surfaces are deterministic,
so the re-export changes only the window.

### Worst cases (archived)

Worst final-canonical holdout shape regressions: GR3CFQQK +1.42% and AU439145 +1.05% — both tuned-region-overlap charts; neither exceeds the +5% per-chart blocker. Worst guard ratios for final canonical: JP34NC8G__JP54NC8J 1.0002, everything else at or below 1.0000. Per-pair plot rows and records are archived gzipped in `corpus191_controls/`; `ANALYSIS.md` ranks the worst cells with exact file references. The control-regression evidence (canonicaltopo +10.4% on US3EC08M__US5BALAE) is in `US3EC08M__US5BALAE.canonicaltopo.{plot.gz,records.tsv.gz}`.

### Cost

Mean wall per cell: canonical 56 s vs naive 9.5 s (max 177 s, peak RSS 562 MiB) — about 6x the baseline cost, same order as the other insertion variants and the dense tension reference (mean 47 s).

### Corpus conclusion

The corpus evidence is mixed-positive. Final canonical is the only variant passing the frozen verdict rule on the holdout file, and the causal controls now separate the effects cleanly: resolution is a small positive, raw strip-profile heights alone are guard-hostile, the tension solve is the dominant shape term and the guard repair, and strip-profile allocation adds robustness (tighter interval, fewer clamps, no NO3B guard regression). But the independence caveat is real, the mean shape gain over naive is only ~4%, and two tuned-region-overlap charts still regress slightly. This is not a promotion claim; #170/#161 stay open for the author.

## Stale focused GR3 corpus evidence

The archived `corpus191/` numbers predate the wall correction, canonical rewiring, pocket bootstrap, and strip-profile/budget repair. They are historical only and must not be quoted as current product evidence.

## Post-#192 typed-wall validation (branch at d3418b7)

The accepted causal evidence was re-verified on post-#192 master against charts regenerated from the raw
`.000` cells with the typed converter — the only inputs that exercise #192 typed-wall ingest. Full details:
`gr3_headline/postwall_typed/SUMMARY.md`; the legacy-input backward-compatibility rerun is separate in
`gr3_headline/postwall/SUMMARY.md`. Typed conversion proves the GR3 coarse chart carries 366 walls, all
`COASTLINE 0`, zero SLCONS quays (the truth chart adds 5 `QUAY 3` walls, scoring-only). Results on typed
inputs: blind-pit metrics byte-identical (canonical shelf 0/31, recovery 0.368); all three exact GR3
controls byte-identical to the accepted pre-wall rows (canonical final RMSE 4.2372 / recovery 47.9%,
resolution-only 4.6790 / 20.7%, dense tension 4.0933 / 40.0%). The causal ordering is unchanged and the
causal figure still represents current evidence. The retired `wall zero-datum 15535/15535` symptom is
replaced by a pure `wall-nodes` census: post-#192 input assembly owns wall depth at ingest
(coastline → 0, quay → source dry height), so zero on a coastline is the correct typed value, not an
unresolved stub.

## Validation on the final branch state

- Debug build: green.
- `(cd build/debug && ctest --output-on-failure)`: 2/2 suites passed; no failures.
- Blind-pit probe: green; canonical `shelf=0/31`, recovery 36.8%.
- Exact final canonical GR3 row regenerated after the final code state.
- GR3 allocation diagnostics regenerated in resolution-only and strip-profile modes.

Scoped lint (`clang-format`, `cppcheck`, `lizard`) on the touched C++ files: green.

## What remains open

1. Author review of the corpus evidence: whether the region-overlap caveat requires a stricter region-separated split before any promotion question is even posed. The promotion decision itself belongs to #170/#161 and is not advanced here.
2. GR3CFQQK and AU439145 hidden-rung shape regressions (+1.4%/+1.1%) — small but real; worth a focused look before any promotion discussion.
3. The tension reference guard regression on tune US3EC08M__US5BALAD (+14.6%) is unexplained; relevant to #170 rather than this ticket, recorded here so it is not lost.
4. Keep typed walls and the leaky stub-depth caller protocol in #192 item 1.
5. Do not flip the surface default, close #170/#172, or claim promotion from this evidence.
