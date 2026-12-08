# #170 — tension_surface promotion gate

Audience: the author deciding whether `tension` becomes the product default in `#172`.

Reproduce: `backlog/glm/tension_gate/corpus_170.sh` (17 pairs × 4 variants), then inspect
`corpus170/summary_holdout.md`, `summary_tune.md`, and `summary_full.md`. The script is resumable;
`JOBS`, `CAP_MB`, `FORCE`, and `ONLY` control execution.

## Result

`AGENT RECOMMENDATION: keep opt-in; author decision pending.`

This is not a rejection of the tension mechanism. It is the measured answer to the narrower product
question: the `#159` defaults do not clear the frozen `#167` promotion rule.

## Harness and variants

`crossband_bench --variant` now selects product surfaces through the `#161` registry
(`buildSurface`/`findSurfaceMethod`). The private naive/scheduler/strip/tension construction branches are
removed from the bench. The four measured cells are:

| variant | exact bench spelling |
|---|---|
| naive | `--variant naive` |
| canonical | `--variant canonical` |
| coarseonly | `--variant canonical --sched-coarse-only` |
| tension | `--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0` |

The full corpus is `corpus_full.txt`: the deterministic union of frozen `corpus/tune.txt` followed by
`corpus/holdout.txt` (17 pair cells over 7 coarse charts). The promotion decision uses the hold-out
summary; tune and full-corpus tables are context, not a second gate.

Every cell passes `--densify-max-depth 0`. That suppresses only the synthetic-isobath emission tail,
which is common to all variants and unused by this bench; it does not change the surface geometry. It
keeps the registry call affordable after `#171` made `buildSurface` attach product confidence. Wall-time
rows below therefore measure surface construction plus the bench, not production isobath emission.

## Hold-out verdict

All 48 hold-out cells are present and none failed. Exact generated evidence:
[summary_holdout.md](corpus170/summary_holdout.md) / [summary_holdout.tsv](corpus170/summary_holdout.tsv).

```text
VERDICT variant=tension shape_geomean=0.9474 shape_ci95=[0.8515,1.0264] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=2 guard_geomean=0.9152 guard_ci95=[0.8704,0.9695] guard_worst=1.0660 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=NOT MET
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9567 shape_ci95=[0.8695,1.0338] turn_geomean_over_coarseonly=0.6865 turn_ci95=[0.5193,0.8748]
```

The point estimate is a 5.3% shape improvement over naive, but it does not promote: the shape interval
crosses 1.0, two charts are worse by more than 5%, and the guard tripwire is not clean. The two failed
shape charts are JP44MONC (ratio 1.0632) and AU439145 (1.0614). The worst measured tension guard cell is
NO3B1208__NO5E1209 at 1.0660, above the +2% tripwire. Against the coarse-only flip control, positional
shape is still uncertain (0.9567, CI [0.8695,1.0338]); the statistically clear gain is smoothness/turning
angle (0.6865, CI [0.5193,0.8748]).

Per-chart hold-out hidden-rung ratios to naive:

| coarse chart | canonical | coarseonly | tension |
|---|---:|---:|---:|
| NO3B1208 | 1.0035 | 0.9899 | 0.9653 |
| JP44MONC | 0.9918 | 0.9877 | 1.0632 |
| JP34NC8G | 1.0188 | 1.0153 | 0.9037 |
| GR3CFQQK | 1.0014 | 0.9978 | 1.0283 |
| GR4APP12 | 0.9571 | 0.9570 | 0.7140 |
| AU439145 | 0.9984 | 0.9957 | 1.0614 |
| US3EC08M | 0.9865 | 0.9896 | 0.9477 |

## Tune and full-corpus context

Tune is context for the already-designed defaults, not the promotion split. It also fails the frozen rule:

```text
VERDICT variant=tension shape_geomean=0.9221 shape_ci95=[0.8103,1.0243] shape_signs better=3 worse=2 unchanged=0 of=5 shape_charts_worse_than_+5%=1 guard_geomean=0.9260 guard_ci95=[0.8434,1.0167] guard_worst=1.0370 rule=NOT MET
```

The 17-pair full corpus gives the same answer rather than a split artifact:

```text
VERDICT variant=tension shape_geomean=0.9472 shape_ci95=[0.8535,1.0259] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=2 guard_geomean=0.9188 guard_ci95=[0.8641,0.9709] guard_worst=1.0660 guard_measured_pairs=15 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=NOT MET
CELLS present=68 of 68 failed=0
```

For context, neither canonical nor the coarse-only control clears the shape interval either
(hold-out canonical 0.9938 CI [0.9795,1.0058]; coarse-only 0.9903 CI [0.9773,1.0015]). That does not
promote tension; it means this corpus cannot statistically separate small positional-shape changes from
noise. Canonical additionally has a +6.03% guard cell on US3EC08M__US5BALAE, while coarse-only's worst
hold-out guard ratio is 1.0049.

Generated tables: [summary_tune.md](corpus170/summary_tune.md),
[summary_full.md](corpus170/summary_full.md), and their `.tsv` companions.

## Shape, eye, and flat-face evidence

The positional hidden-rung axis is mixed: tension improves GR4APP12 to 0.7140, JP34NC8G to 0.9037,
US3EC08M to 0.9477, and NO3B1208 to 0.9653, while worsening JP44MONC to 1.0632, AU439145 to 1.0614,
and GR3CFQQK to 1.0283.

The eye metrics are much more consistently positive. Mean turning angle of the hidden-rung
reconstruction falls in every hold-out chart, especially GR4APP12 27.30→8.96 deg, JP34NC8G
31.45→18.30 deg, JP44MONC 32.22→16.88 deg, and US3EC08M 20.15→13.87 deg. Fragment counts move only
slightly and remain far below the truth contour's own component count in these sparse charts; there are
zero tiny islands in the measured rows.

The flat-face fraction also falls in every chart:

| coarse chart | naive flat/total | tension flat/total | flat fraction naive → tension |
|---|---:|---:|---:|
| NO3B1208 | 167975/355777 | 124332/388023 | 47.2% → 32.0% |
| JP44MONC | 14560/35348 | 10544/110525 | 41.2% → 9.5% |
| JP34NC8G | 50857/96917 | 50565/165568 | 52.5% → 30.5% |
| GR3CFQQK | 60126/140204 | 36474/203884 | 42.9% → 17.9% |
| GR4APP12 | 33910/92890 | 21479/162423 | 36.5% → 13.2% |
| AU439145 | 313296/559123 | 272794/621556 | 56.0% → 43.9% |
| US3EC08M | 310051/359314 | 297955/421500 | 86.3% → 70.7% |

This is real evidence for the mechanism's intended visual effect, but it is not the promotion objective
by itself. The objective is positional hidden-rung reconstruction under the frozen interval rule.

## Guard evidence

Tension's aggregate guard number improves (`guard_geomean=0.9152`, CI [0.8704,0.9695]), driven especially
by NO3B1208__NO5D1211 (0.6102), GR3CFQQK__GR5QQK08 (0.8499), GR4APP12__GR5V6K03 (0.9036), and
US3EC08M__US5BALAF (0.9002). That aggregate improvement does not matter for promotion because the axis is
a tripwire: NO3B1208__NO5E1209 is 1.0660, above +2%.

The matched strata show why both statements can be true. In JP34NC8G__JP54NC8J, affected soundings improve
15.314→14.859 m while untouched soundings worsen 8.860→9.151 m. In NO3B1208__NO5E1209, affected soundings
improve slightly (20.965→20.538 m) but untouched soundings worsen (15.869→17.051 m). Tension changes depth
well beyond the nominal insertion-adjacent stratum because it is a global smooth surface, so a local
"unaffected" label is not a no-change control. JP44MONC has `snd n=0` and contributes no guard evidence.

Band-5 p95 over-depth (metres, all overlapping truth soundings; JP44 rows are unmeasured) is mostly
lower under tension, with small worsenings on AU439145:

| pair | naive | canonical | coarseonly | tension |
|---|---:|---:|---:|---:|
| NO3B1208__NO5D1211 | 83.000 | 83.000 | 83.000 | 0.000 |
| NO3B1208__NO5D1311 | 19.000 | 19.000 | 19.000 | 4.069 |
| NO3B1208__NO5E1209 | 13.855 | 13.855 | 13.855 | 0.818 |
| JP34NC8G__JP54NC8J | 4.400 | 4.400 | 4.400 | 1.906 |
| GR3CFQQK__GR5QQK08 | 9.100 | 9.000 | 9.026 | 6.194 |
| GR4APP12__GR5V6K03 | 8.510 | 8.400 | 8.438 | 8.000 |
| AU439145__AU5HAS01 | 1.447 | 1.444 | 1.447 | 1.565 |
| AU439145__AU5HIN01 | 1.200 | 1.200 | 1.200 | 1.305 |
| US3EC08M__US5BALAE | 1.069 | 1.069 | 1.069 | 0.917 |
| US3EC08M__US5BALAF | 2.487 | 2.487 | 2.487 | 0.432 |

Thus over-depth is not the blocker; the blocker is the +6.60% RMSE tripwire cell plus the shape gate.

## Cost on AU439145

Cost rows are the maximum over the three AU439145 truth cells in the parallel corpus harness. `surface
wall` is the registry surface-build timer; `total wall` is the complete bench process including the
hidden-rung duplication and guard evaluation. Both exclude production synthetic-isobath emission because
`--densify-max-depth 0` was required for a feasible registry measurement.

| variant | max surface wall s | max total wall s | peak RSS MiB |
|---|---:|---:|---:|
| naive | 40.76 | 77.93 | 351.9 |
| canonical | 86.78 | 176.99 | 435.1 |
| coarseonly | 88.67 | 180.93 | 438.6 |
| tension | 37.18 | 132.29 | 533.7 |

Tension is cheaper in wall time than the canonical scheduler on this chart but uses the most memory
(about 1.52× naive peak RSS). These are comparative harness costs under three-way parallelism, not a
production benchmark.

## Visual evidence

Selection rule: rank each coarse chart by the tension/naive bracketed hidden-rung mean ratio in the
first truth pairing, then take the three lowest ratios as best and the three highest as worst. The
selected first-pair ratios were: best `GR4APP12__GR5V6K02` 0.714, `JP34NC8G__JP54NC8H` 0.904,
`US3EC08M__US5BALAD` 0.946; worst `GR3CFQQK__GR5QQK01` 1.029, `AU439145__AU5CPT01` 1.061,
`JP44MONC__JP54MONC` 1.063.

Each pair has a four-panel plan crop and a four-panel vertical section in `crops/`:

| chart | plan crop | section |
|---|---|---|
| GR4APP12__GR5V6K02 | [plan](crops/GR4APP12__GR5V6K02.plan.png) | [section](crops/GR4APP12__GR5V6K02.section.png) |
| JP34NC8G__JP54NC8H | [plan](crops/JP34NC8G__JP54NC8H.plan.png) | [section](crops/JP34NC8G__JP54NC8H.section.png) |
| US3EC08M__US5BALAD | [plan](crops/US3EC08M__US5BALAD.plan.png) | [section](crops/US3EC08M__US5BALAD.section.png) |
| GR3CFQQK__GR5QQK01 | [plan](crops/GR3CFQQK__GR5QQK01.plan.png) | [section](crops/GR3CFQQK__GR5QQK01.section.png) |
| AU439145__AU5CPT01 | [plan](crops/AU439145__AU5CPT01.plan.png) | [section](crops/AU439145__AU5CPT01.section.png) |
| JP44MONC__JP54MONC | [plan](crops/JP44MONC__JP54MONC.plan.png) | [section](crops/JP44MONC__JP54MONC.section.png) |

The images support a mixed reading rather than a clean win. In JP34 and US the tension hold-out
section follows the pinned full-surface profile more closely across the strip than the sparse CDT
controls. In GR4 the tension profile is smoother but the cross-section also shows larger depth
excursions away from the pinned profile outside the central strip. In AU, GR3, and JP44 parts of the
reconstruction remain long straight chords or overshoot the pinned profile; JP44's section ends in a
visible deep overshoot. These are qualitative aids only; they do not override the quantitative gate.

## Measurement caveats

1. The hidden-rung instrument is still `strip_bench`'s thinned-chart bench. For tension it rebuilds
   the TIN through `buildMeshFromCdtInput`, whose wall-depth resolution is not identical to the direct
   tension TIN returned by the `#161` registry. Thus the full-surface guard/flat census and the
   hidden-rung shape axis are related, but not literally measurements of the same tension TIN object.
   Fixing that architectural mismatch requires changes in `src/densify.cpp`/`src/validate/strip_bench.cpp`,
   outside this ticket's Touches.
2. The registry tension path exposes an existing product inconsistency: raw `CdtInput` wall nodes enter
   tension with depth zero, while naive/canonical surfaces copy a nearby non-wall depth. In this corpus
   the unique zero-depth wall-node counts are large (for example 45,754 in NO3B1208 and 143,304 in
   US3EC08M). This affects the full-surface guard and flat-face census and must be resolved before any
   future default-promotion claim.
3. Tension hidden-rung numbers are not bitwise identical when the same coarse chart is reused with a
   different truth chart, even though the hidden bench input should be truth-independent:

   | coarse chart | duplicate cells | recon mean range m | relative spread | p95 range m |
   |---|---:|---:|---:|---:|
   | AU439145 | 3 | 155.722–155.768 | 0.030% | 1.485 |
   | GR3CFQQK | 2 | 204.453–204.575 | 0.060% | 8.626 |
   | GR4APP12 | 2 | 97.139–97.139 | 0.000% | 0.000 |
   | JP34NC8G | 2 | 315.204–315.307 | 0.033% | 1.272 |
   | JP44MONC | 2 | 127.409–127.828 | 0.329% | 3.486 |
   | NO3B1208 | 3 | 47.183–47.193 | 0.021% | 0.009 |
   | US3EC08M | 3 | 170.811–171.178 | 0.215% | 4.460 |

   The spread is small for most charts but nonzero, so exact replication should use the archived `.txt`
   cells rather than assume deterministic equality.
4. JP44MONC truth soundings have no overlapping converted public truth coverage (`snd n=0`), so those
   pairs are shape-only. They are counted as unmeasured guard cells, not as guard passes.
5. `--variant oracle` remains as a bench-only ceiling probe over the naive registry surface; it is not
   a product surface registry entry. The retired private spellings (`sched`, `refine`, `relax`) are no
   longer accepted by this tool.
