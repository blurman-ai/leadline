# GR3 canonical causal separation

Fixed validation window: exact headline profile `s=3.9–4.45 km`. Hidden truth is used only to score the rows;
it does not drive the pipeline or the analysis-region selection. Mean naive depth deficit in that window is
11.409 m. Figure: `GR3CFQQK_causal_separation.png`.

## Exact profile/budget results

| row | scheduler allocation | product heights | runtime wall s | RMSE m | deficit recovery | at max-truth sample, naive/product/truth |
|---|---|---|---:|---:|---:|---|
| canonical budget 1024, no strip profile | resolution-only | tension spline | 24.29* | 5.0760 | 1.8% | 20.00 / 20.76 / 34.20 |
| canonical budget 1024, strip profile | Dean strip benefit | tension spline | 36.60 | 5.1344 | 0.0% | 20.00 / 20.00 / 34.20 |
| canonical budget 4096, no strip profile | resolution-only | tension spline | 21.08 | 4.6790 | 20.7% | 20.00 / 23.82 / 34.20 |
| canonical budget 8192, no strip profile | resolution-only | tension spline | 25.00 | 4.6671 | 20.7% | 20.00 / 23.82 / 34.20 |
| canonical budget 16384, no strip profile | resolution-only | tension spline | 23.38 | 4.6958 | 19.8% | 20.00 / 23.42 / 34.20 |
| canonical budget 4096, strip profile | Dean strip benefit | tension spline | 22.80 | 4.2372 | 48.0% | 20.00 / 29.11 / 34.20 |
| canonical budget 8192, strip profile | Dean strip benefit | tension spline | 22.54 | 4.2729 | 45.1% | 20.00 / 28.70 / 34.20 |
| canonical budget 16384, strip profile | Dean strip benefit | tension spline | 25.52 | 4.2949 | 43.5% | 20.00 / 28.44 / 34.20 |
| canonicaltopo 4096, no strip profile | resolution-only topology | none/raw scheduler | 11.57 | 5.1065 | -0.02% | 20.00 / 20.99 / 34.20 |
| canonicaltopo 4096, strip profile | Dean strip benefit topology | none/raw scheduler | 14.35 | 4.5169 | 33.4% | 20.00 / 27.07 / 34.20 |
| dense tension reference | ODT dense free mesh | tension spline | 24.88* | 4.0933 | 40.0% | 20.00 / 25.53 / 34.20 |

`*` measured in the earlier exact runs; all other rows are in this directory. `canonical-final.rows` is the
canonical budget-4096 strip-profile row regenerated on the final code state.

`canonicaltopo` is a diagnostic raw-topology control only. It is deliberately outside the product registry and
is not a user-facing product method. The older `canonicalp18192` resolution-only control file in this directory uses the
earlier, less precise `canonicalp1` name.

## Source-visible analysis region

Artifact/probe: `../gr3_allocation_diagnostic.cpp`, rerun by `../run_gr3_allocation_diagnostic.sh`; outputs:
`../gr3_allocation_diagnostic.txt` (resolution-only allocation) and `../gr3_allocation_diagnostic_profile.txt`
(strip-profile allocation).

The region is a 1000 m capsule around two source-chart cartographic soundings, verified by the probe at exactly
their chart positions: 26.0 m at `(35340.4,51695.5)` and 34.0 m at `(36160.6,51665.8)` world metres. Nested
500 m and 250 m capsules measure the core. The probe uses only source-chart geometry for the region; hidden
truth is not read.

## Allocation measurements

Resolution-only scheduler allocation (`profileSpanning` disabled):

| budget | inserted in 1000 m capsule | inserted in 500 m core | inserted in 250 m core | mean face edge in capsule |
|---:|---:|---:|---:|---:|
| 1024 | 12 | 6 | 1 | 129.6 m |
| 4096 | 32 | 16 | 3 | 127.0 m |
| 8192 | 57 | 24 | 5 | 122.8 m |
| dense tension | 105 free | 48 free | 27 free | 115.4 m |

Strip-profile allocation (`profileSpanning` enabled):

| budget | inserted in 1000 m capsule | inserted in 500 m core | inserted in 250 m core |
|---:|---:|---:|---:|
| 1024 | 0 | 0 | 0 |
| 4096 | 11 | 10 | 6 |
| 8192 | 36 | 21 | 7 |

Interpretation:

1. At budget 1024 the strip-profile allocation never reaches the depression: every insertion is consumed
   elsewhere. This exactly matches the 0.0% recovery of `canonical1024profile`.
2. Resolution-only insertion does reach the region when budget grows, but plateaus at about 20.7% recovery.
   Extra nodes are spread over the whole chart and do not encode the depression's sounding/strip evidence.
3. The mean edge length in the whole capsule is not the discriminating variable: at resolution-only budget
   8192 it is already close to dense tension (122.8 m versus 115.4 m), while the 250 m core has only five
   inserted canonical nodes versus 27 dense-tension free nodes.
4. Strip-profile evidence does not primarily win by adding many more nodes. At budget 4096 it places only 11
   insertions in the capsule, but they are high-benefit evidence-bearing positions/heights; the raw topology
   control already recovers 33.4%, and the tension solve on that topology reaches 48.0%.

## Candidate generation/rejection inside the region

At resolution-only budget 8192 inside the 1000 m capsule:

- generated: 572 coarse-face candidates and 2 flat-ear candidates;
- inserted: 55 coarse and 2 flat ears;
- rejected: 87 coarse `spacing`, 55 flat-ear `sounding_guard`, 2 flat-ear `spacing`;
- post-run final-face diagnosis still has 435 `coarse_candidate_path` faces inside, so unmet coarse demand
  remains even after 8192 insertions.

The dominant explicit rejection inside is `spacing` for coarse candidates and `sounding_guard` for flat ears.
Broad interiors are therefore **not** absent from candidate generation. The failure is the scheduler's priority/
evidence model: resolution-only coarse candidates all carry zero isobath benefit and compete only by oversize
ratio, while the evidence-bearing depression needs strip/sounding-aware height defect evidence.

At strip-profile budget 8192 inside the same capsule, generated coarse candidates have median benefit 252.7 m²;
inserted inside coarse candidates have median benefit 3679.6 m². Outside inserted coarse candidates have median
benefit 4978.4 m², so the mechanism still spends most budget outside the small capsule — expected for a global
surface — but the few admitted inside candidates are evidence-bearing rather than resolution-only.

## Causal conclusion

| factor | measured effect | conclusion |
|---|---|---|
| topology budget | 1024→4096 resolution-only recovery 1.8%→20.7%; strip-profile 1024 has zero nodes in the capsule and 0% recovery | necessary |
| larger resolution-only budget | 4096→8192→16384 stays near 20% | not sufficient |
| coplanar/P1-like topology control | `canonicaltopo4096noprofile` recovers ~0% | shape height evidence is necessary |
| sounding-calibrated Dean strip-profile evidence | `canonicaltopo4096profile` recovers 33.4% without the tension solve | primary missing evidence class |
| derivative-aware tension solve | full canonical on the same topology recovers 48.0% versus 33.4% raw topology | adds propagation/smoothing beyond the strip-profile heights |
| dense tension reference | 40.0% on this one profile | not a promotion benchmark; final canonical exceeds it here but corpus evidence is still absent |

The smallest generic repair is therefore not a new truth-fitted depression filler. It is to wire the already
public, source-driven strip-profile evidence into canonical insertion allocation and initial heights:
Dean (1991) power-law strip profiles calibrated from cartographic soundings by Shepard IDW, using adjacent
source contour rungs and strip width. The final heights remain the derivative-aware tension spline solve.

The final canonical scheduler architecture uses budget 4096 because that is the smallest tested budget that
places evidence-bearing insertions in the source-visible depression region; larger budgets do not improve the
exact profile and cost memory. This is not a surface-registry default flip: the product remains `canonical`.

## Remaining limitations

- This is one exact chart/profile. It is causal evidence, not corpus promotion evidence.
- The fixed window is validation-selected; the capsule itself is source-sounding-derived.
- No broad corpus has been run. The next evidence step is a controlled corpus comparison of final canonical
  against naive, resolution-only canonical, raw topology, and dense tension controls.
