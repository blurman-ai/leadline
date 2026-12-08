# #170 — tension_surface promotion gate, post-#191 / pre-#192 intermediate control

Audience: the author deciding whether `tension` becomes the product default in `#172`.

## Result

`POST-#191 / PRE-#192 INTERMEDIATE CONTROL: dense tension is a diagnostic reference in this state, not a distinct default candidate; this is not final post-wall promotion evidence. Author decision pending.`

This is not the author's promote/keep-opt-in/reject decision and not final post-#192 evidence. It is the
analytical answer for the intermediate post-#191/pre-#192 state: canonical now uses the same derivative-aware tension height solve on a much smaller
scheduler topology, and dense tension still does not clear the frozen #167 rule.

## Wall-semantics status

This entire `corpus170_post191` run predates master `d3418b71a06f476d7109f2508910c8110960373a` (#192 typed
walls). It is retained as a labelled intermediate/control for the post-#191 canonical architecture. Because
#192 changes wall semantics and real-chart constraints, these numbers must not be quoted as final
promotion evidence. The authoritative corpus must be rerun after the orchestrator fast-forwards this
branch to the post-wall head.

## Harness and comparability

The frozen benchmark is unchanged: `corpus_full.txt` is the deterministic union of `corpus/tune.txt` and
`corpus/holdout.txt` (17 pair cells over 7 coarse charts), scored by the frozen #154/#167
`summarize_corpus_154.py`. The post-#191 run is in `corpus170_post191/`; the pre-#191 run remains in
`corpus170/` as superseded context. They are never mixed in one verdict.

Measured cells:

| variant | exact bench spelling | post-#191 meaning |
|---|---|---|
| naive | `--variant naive` | no insertion baseline |
| canonical | `--variant canonical` | product default: scheduler topology, Dean strip-profile allocation/evidence, budget 4096, derivative-aware tension height solve |
| coarseonly | `--variant canonical --sched-coarse-only` | canonical restricted to coarse-face topology sources; still uses post-#191 evidence-bearing initial heights and the tension height solve |
| tension | `--variant tension --tension-navier-contours --tension-adaptive-power --tension-fc-normal 4.0 --tension-curv-gain -0.5 --tension-aniso 1.0` | dense ODT topology plus the tensioned height solve |

The coarse-only row is no longer the pre-#191 raw-P1/flip-control meaning. It is now a topology-source
control, not a control that isolates the tension height solve. The causal raw-height/resolution controls
belong to #191 and are cited only as context here.

#191 also changed the naive baseline through the wall-depth contract. Therefore absolute pre/post means are
not a like-for-like time series; only ratios within each epoch are comparable. That is one reason the old
run is labelled superseded rather than merged into the new tables.

Every scoring cell uses `--densify-max-depth 0`; this suppresses only the unused synthetic-isobath emission
tail. Plot rows use fixed centres from `plot_centers.tsv` (the frozen pre-#191 naive worst site for the
same pair), so all four panels in a crop share the same plan window and section line. The fixed window
changes only visual rows, never the scores.

## Post-#191 hold-out verdict

All 48 hold-out cells are present and none failed. Exact generated evidence:
[summary_holdout.md](corpus170_post191/summary_holdout.md) /
[summary_holdout.tsv](corpus170_post191/summary_holdout.tsv).

```text
VERDICT variant=canonical shape_geomean=0.9594 shape_ci95=[0.9217,0.9927] shape_signs better=5 worse=2 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9849 guard_ci95=[0.9695,0.9959] guard_worst=1.0002 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=MET
VERDICT variant=coarseonly shape_geomean=0.9878 shape_ci95=[0.9613,1.0105] shape_signs better=4 worse=3 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9878 guard_ci95=[0.9751,0.9963] guard_worst=1.0006 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=1 rule=NOT MET
VERDICT variant=tension shape_geomean=0.9405 shape_ci95=[0.8488,1.0147] shape_signs better=5 worse=2 unchanged=0 of=7 shape_charts_worse_than_+5%=1 guard_geomean=0.9700 guard_ci95=[0.9358,0.9894] guard_worst=1.0022 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=0 rule=NOT MET
VSFLIP variant=canonical shape_geomean_over_coarseonly=0.9712 shape_ci95=[0.9556,0.9863] turn_geomean_over_coarseonly=0.9768 turn_ci95=[0.9616,0.9913]
VSFLIP variant=tension shape_geomean_over_coarseonly=0.9521 shape_ci95=[0.8778,1.0178] turn_geomean_over_coarseonly=0.6851 turn_ci95=[0.5156,0.8702]
CELLS present=48 of 48 failed=0
```

In this pre-wall intermediate control, canonical passes the frozen hold-out rule and dense tension does not. Dense tension has the better positional
shape point estimate (0.9405 versus canonical 0.9594), but its interval crosses 1.0 and AU439145 is 1.0616,
worse than the +5% per-chart limit. Canonical's interval is below 1.0, no chart breaches +5%, and its worst
guard ratio is 1.0002. Dense tension's guard tripwire is clean in this post-#191 hold-out run (worst 1.0022),
so the blocker is the shape rule, not a guard catastrophe.

Per-chart hold-out hidden-rung ratios to naive:

| coarse chart | canonical | tension |
|---|---:|---:|
| NO3B1208 | 0.9776 | 0.9717 |
| JP44MONC | 0.9325 | 1.0420 |
| JP34NC8G | 0.9832 | 0.8971 |
| GR3CFQQK | 1.0142 | 0.9857 |
| GR4APP12 | 0.8663 | 0.7112 |
| AU439145 | 1.0105 | 1.0616 |
| US3EC08M | 0.9399 | 0.9630 |

The important comparison is no longer “insertion versus no insertion”. Canonical already uses the tensioned
height solve. Dense tension's remaining distinction is dense topology/global degrees of freedom. That extra
density buys a better mean shape point estimate on some charts and smoother isobaths, but it is less robust
on AU/JP44, carries a much larger topology, and fails the frozen decision rule.

## Tune and full-corpus context

The tune split is diagnostic only, not promotion evidence. Its rows still matter because dense tension's
worst full-corpus guard regression lives there:

```text
TUNE canonical rule=NOT MET shape_geomean=0.9612 shape_ci95=[0.9087,1.0064] guard_worst=1.0016
TUNE coarseonly rule=NOT MET shape_geomean=0.9833 shape_ci95=[0.9507,1.0129] guard_worst=1.0010
TUNE tension rule=NOT MET shape_geomean=0.9155 shape_ci95=[0.8066,1.0113] guard_worst=1.1459
CELLS present=20 of 20 failed=0
```

The tune guard regression is dense tension on US3EC08M__US5BALAD (RMSE ratio 1.1459). It does not overturn
the shape-first hold-out verdict, but it is a retained risk signal and must stay visible. The full union
summary has 68/68 cells and no missing/failed rows; its canonical row remains MET because the frozen rule
uses the seven-chart hold-out geometry even when guard coverage is pooled.


## Shape, eye, and flat-face evidence

Dense tension remains the smoothest surface by eye metrics. In the #191 six-variant measurement of the same
frozen hold-out, tension's mean hidden-rung turning angle is lower than canonical on every chart, with the
largest differences on GR4APP12, JP34NC8G, JP44MONC, and US3EC08M. It also removes many more equal-depth
flat faces because it inserts a dense free-node population.

Those eye benefits do not amount to a separate default case after #191:

1. canonical already obtains the same derivative-aware height solver on a much smaller topology;
2. canonical, not dense tension, is the variant that clears the frozen shape-first interval rule;
3. dense tension still has a >5% positional shape regression on AU439145 and a wide bootstrap interval;
4. the smoothness benefit is visible, but the frozen objective is hidden-rung reconstruction, not smoothness
   alone.

Exact post-#191 eye/flat tables are in `corpus170_post191/summary_holdout.md`.

## Guard and p95 over-depth

Post-#191 dense tension guard is much cleaner than in the superseded pre-#191 run. The worst hold-out RMSE
ratio is 1.0022, below the +2% tripwire. Canonical is also clean at 1.0002. The guard therefore does not
rescue or condemn dense tension; it leaves the shape rule as the deciding evidence.

| hold-out pair | naive | canonical | coarseonly | tension |
|---|---:|---:|---:|---:|
| NO3B1208__NO5D1211 | 0.000 | 0.000 | 0.000 | 0.000 |
| NO3B1208__NO5D1311 | 4.069 | 4.069 | 4.069 | 4.069 |
| NO3B1208__NO5E1209 | 0.300 | 0.300 | 0.300 | 0.818 |
| JP44MONC__JP54MONC | n/a | n/a | n/a | n/a |
| JP44MONC__JP54MOND | n/a | n/a | n/a | n/a |
| JP34NC8G__JP54NC8J | 1.950 | 1.987 | 1.977 | 1.906 |
| GR3CFQQK__GR5QQK08 | 6.050 | 6.022 | 6.022 | 6.194 |
| GR4APP12__GR5V6K03 | 7.146 | 7.585 | 7.585 | 8.000 |
| AU439145__AU5HAS01 | 1.447 | 1.427 | 1.444 | 1.565 |
| AU439145__AU5HIN01 | 1.264 | 1.264 | 1.264 | 1.305 |
| US3EC08M__US5BALAE | 1.045 | 1.069 | 1.069 | 0.917 |
| US3EC08M__US5BALAF | 0.269 | 0.275 | 0.275 | 0.432 |

The p95 rows are a tripwire context, not an objective. They do not change the verdict.

## Cost on AU439145

Cost rows are the maximum over the three AU439145 truth cells in the parallel corpus harness. `surface wall`
is the registry surface-build timer; `total wall` is the complete bench process including hidden-rung
duplication and guard evaluation. Both exclude production synthetic-isobath emission.

| variant | max surface wall s | max total wall s | peak RSS MiB |
|---|---:|---:|---:|
| naive | 9.51 | 16.74 | 353.2 |
| canonical | 57.52 | 107.16 | 563.0 |
| coarseonly | 77.73 | 99.90 | 505.9 |
| tension | 41.53 | 82.92 | 532.0 |

Post-#191 dense tension is not cheaper in topology size, but on this AU corpus it is not the costliest
process: canonical has the larger measured wall/RSS because scheduler allocation and its height solve are
included in the surface timer. Either way, cost does not compensate for dense tension failing the shape
gate.

## Visual evidence

Selection rule kept comparable with the pre-#191 report: rank each coarse chart by the tension/naive
bracketed hidden-rung mean ratio in the first truth pairing, then take the three lowest ratios as best and
the three highest as worst. The post-#191 ranking keeps the same six charts: best GR4APP12, JP34NC8G,
US3EC08M; worst GR3CFQQK, JP44MONC, AU439145.

| chart | plan crop | section |
|---|---|---|
| GR4APP12__GR5V6K02 | [plan](crops_post191/GR4APP12__GR5V6K02.plan.png) | [section](crops_post191/GR4APP12__GR5V6K02.section.png) |
| JP34NC8G__JP54NC8H | [plan](crops_post191/JP34NC8G__JP54NC8H.plan.png) | [section](crops_post191/JP34NC8G__JP54NC8H.section.png) |
| US3EC08M__US5BALAD | [plan](crops_post191/US3EC08M__US5BALAD.plan.png) | [section](crops_post191/US3EC08M__US5BALAD.section.png) |
| GR3CFQQK__GR5QQK01 | [plan](crops_post191/GR3CFQQK__GR5QQK01.plan.png) | [section](crops_post191/GR3CFQQK__GR5QQK01.section.png) |
| JP44MONC__JP54MONC | [plan](crops_post191/JP44MONC__JP54MONC.plan.png) | [section](crops_post191/JP44MONC__JP54MONC.section.png) |
| AU439145__AU5CPT01 | [plan](crops_post191/AU439145__AU5CPT01.plan.png) | [section](crops_post191/AU439145__AU5CPT01.section.png) |

The panels use one fixed cross-variant crop and section per pair. In JP34/US/GR4 the dense tension section
is visibly smoother and often closer to the pinned full-surface profile. In AU/JP44 the same density can
overshoot or cut across the bracketing structure. Canonical is visibly less smooth than dense tension but
is the more conservative positional surface. These images explain the numbers; they do not override them.

## Superseded pre-#191 context

These numbers are preserved only to explain what changed. They measured the pre-#191 canonical scheduler
and the old wall-depth behaviour and must not be quoted as current product evidence.

| evidence row | pre-#191 hold-out | post-#191 hold-out |
|---|---|---|
| canonical shape geomean / CI | 0.9938 / [0.9795,1.0058] | 0.9594 / [0.9217,0.9927] |
| canonical rule | NOT MET | MET |
| tension shape geomean / CI | 0.9474 / [0.8515,1.0264] | 0.9405 / [0.8488,1.0147] |
| tension rule | NOT MET | NOT MET |
| tension guard worst | 1.0660 | 1.0022 |
| tension vs coarse-only shape / CI | 0.9567 / [0.8695,1.0338] | 0.9521 / [0.8778,1.0178] |
| tension vs coarse-only turn / CI | 0.6865 / [0.5193,0.8748] | 0.6851 / [0.5156,0.8702] |

The wall-depth caveat in the pre-#191 report is superseded: the post-#191 contract forces untyped ENC/COALNE
wall nodes to coastline datum 0 in the measured surface paths instead of mixing copied-neighbour depths with
placeholder zeroes. The remaining architectural input-format repair belongs to #192, not this ticket.

## Duplicate-cell reproducibility

Dense tension duplicate-cell spread is zero in this post-#191 run. For every coarse chart represented by
multiple truth cells, the bracketed reconstruction means and p95 values agree exactly across duplicates:

| coarse chart | duplicate cells | recon mean range m | relative spread | p95 range m |
|---|---:|---:|---:|---:|
| AU439145 | 3 | 155.606–155.606 | 0.000% | 0.000 |
| GR3CFQQK | 2 | 139.980–139.980 | 0.000% | 0.000 |
| GR4APP12 | 2 | 97.148–97.148 | 0.000% | 0.000 |
| JP34NC8G | 2 | 316.111–316.111 | 0.000% | 0.000 |
| JP44MONC | 2 | 128.685–128.685 | 0.000% | 0.000 |
| NO3B1208 | 3 | 46.347–46.347 | 0.000% | 0.000 |
| US3EC08M | 3 | 170.478–170.478 | 0.000% | 0.000 |

This removes the pre-#191 hidden-rung duplicate inconsistency for the measured bench path. It does not by
itself prove bitwise identity of every internal TIN object, but there is no remaining measured duplicate
spread in this corpus.


## Measurement caveats

1. The hidden-rung instrument remains the frozen `strip_bench` thinned-chart instrument. It is the required
   comparator for this ticket, not a new claim that it is the ideal instrument.
2. JP44MONC truth soundings have no overlapping converted public truth coverage (`snd n=0`), so those pairs
   are shape-only and unmeasured on the guard axis.
3. The hold-out file reuses fine cells in regions already represented in tune. This is the frozen #167
   split; the independence caveat is unchanged and is why a MET verdict is evidence for the author, not an
   automatic agent decision.
4. Cost was measured under corpus parallelism and is comparative, not a production benchmark.
5. `--variant oracle` and `canonicaltopo` are bench-only diagnostics, not product surface registry entries.
