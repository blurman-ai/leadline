# #154 — shape quality as the objective: the 15-pair two-axis re-score

Audience: the executor agent who scores the next inserted-height-source experiment (#139 line heights,
Coons/HSS). This is the baseline table that experiment is compared against, and the rule it is judged by.

Reproduce: `backlog/glm/shape_gate/corpus_154.sh` (15 pairs × 6 variants, ~35 min at `JOBS=3`), then
`summarize_corpus_154.py`. Raw cells, the per-sounding tables (`.records.tsv.gz`, the join input for the
matched strata) and the full generated tables: `corpus154/` (`summary.md`, `summary.tsv`).

## The rule

1. **Objective — shape.** Hidden-isobath reconstruction deviation in world metres, the isobath eye
   (mean turning angle, components), the flat-face census. Promotion needs `shape_geomean < 1.0` with no
   chart worse than +5%.
2. **Guard — depth, tripwire only.** Band-5 SOUNDG RMSE: any cell above +2% blocks promotion, a
   strip-style +8%/+77% cell blocks it outright. RMSE is not scored at this stage (DECISIONS 2026-12-04,
   staging amendment); it is reported stratified, and a ratio of exactly 1.0000 is marked *probe-blind*.

The measurements are deterministic: two runs of a cell print identical numbers, so every difference below
is real, not noise. The question is only whether it is large enough to mean anything.

## What the shape axis measures here

One charted rung is removed from the coarse chart, the variant surface is rebuilt on the thinned chart,
the hidden rung is reconstructed through it, and the reconstruction is compared to the charted rung in
world metres (bracketed population: between the two neighbouring rungs, within 2× the median strip width).
Both directions are reported: `recon` (reconstruction → charted rung) is the headline, `ref` (charted rung
→ reconstruction) catches extra loops.

The rung is the chart's **longest drawn interior isobath** whose lower neighbour is not the 0 m datum
(`widestHoldoutLevel`). Two reasons, both measured: the middle rung of a deep ladder is often a line drawn
once — on `NO3B1208` the middle rung is 550 m and its reconstruction deviates 74 957 m, identical for
every variant, i.e. the whole axis dies; and a rung whose only lower neighbour is 0 m leaves no bracket to
classify samples against (`US3EC08M` at 5.4 m), which reports an empty population instead of a number.

| coarse chart | hidden rung | neighbours | median strip width | recon deviation, naive |
|---|---|---|---|---|
| JP34NC8G | 20 m | 10 / 30 | 3.3 km | 358.2 m |
| GR3CFQQK | 10 m | 5 / 20 | 3.5 km | 263.9 m |
| GR4APP12 | 100 m | 50 / 200 | 1.6 km | 141.4 m |
| NO3B1208 | 100 m | 50 / 150 | 0.6 km | 53.0 m |
| AU439145 | 5 m | 2 / 10 | 0.5 km | 150.8 m |
| US3EC08M | 9.1 m | 5.4 / 10.9 | 1.9 km | 199.8 m |

The axis is a property of the **coarse chart**, so it has six cells, not fifteen: the pairs that share a
coarse cell repeat the same number. The guard axis keeps all fifteen.

## Shape result — ratio to naive (below 1 = closer to the hidden rung)

| coarse chart | sched | coarseonly | earsonly | guardoff | strip |
|---|---:|---:|---:|---:|---:|
| JP34NC8G | 1.0448 | 1.0452 | 0.9945 | 1.0301 | 1.0107 |
| GR3CFQQK | 1.0014 | 0.9988 | 1.0024 | 0.9960 | 0.9182 |
| GR4APP12 | 0.9491 | 0.9485 | 1.0000 | 1.0029 | 1.0035 |
| NO3B1208 | 1.0015 | 0.9944 | 1.0075 | 1.0795 | 1.0282 |
| AU439145 | 0.9964 | 0.9975 | 1.0000 | 1.0014 | 1.0041 |
| US3EC08M | 0.9688 | 0.9741 | 0.9821 | 0.9497 | 0.9905 |
| **geomean** | **0.9932** | **0.9927** | **0.9977** | **1.0092** | **0.9919** |
| charts better | 3/6 | 5/6 | 3/6 | 2/6 | 2/6 |

Isobath eye, hidden rung, mean turning angle (deg) — `naive → sched` with the flip control in brackets:

| coarse chart | naive | sched | coarseonly | components naive → sched |
|---|---:|---:|---:|---|
| JP34NC8G | 31.45 | 30.00 | 29.67 | 67 → 66 |
| GR3CFQQK | 35.25 | 35.24 | 35.08 | 233 → 232 |
| GR4APP12 | 27.30 | 26.26 | 26.27 | 13 → 12 |
| NO3B1208 | 23.30 | 23.21 | 23.00 | 140 → 144 |
| AU439145 | 16.05 | 15.78 | 15.83 | 111 → 108 |
| US3EC08M | 20.15 | 18.85 | 18.95 | 33 → 44 |

## Verdicts (shape first, guard second)

```
VERDICT variant=sched       shape_geomean=0.9932 better=3/6 worst_cell=1.0448  guard_geomean=0.9945 worst=1.0060 blind=3  rule=MET
VERDICT variant=coarseonly  shape_geomean=0.9927 better=5/6 worst_cell=1.0452  guard_geomean=0.9976 worst=1.0053 blind=3  rule=MET
VERDICT variant=earsonly    shape_geomean=0.9977 better=3/6 worst_cell=1.0075  guard_geomean=0.9959 worst=1.0000 blind=6  rule=MET
VERDICT variant=guardoff    shape_geomean=1.0092 better=2/6 worst_cell=1.0795  guard_geomean=0.9910 worst=1.0009 blind=2  rule=NOT MET
VERDICT variant=strip       shape_geomean=0.9919 better=2/6 worst_cell=1.0282  guard_geomean=1.0038 worst=1.0807 blind=1  rule=NOT MET
VSFLIP  variant=sched    shape_geomean_over_coarseonly=1.0006  turn_geomean_over_coarseonly=1.0026
VSFLIP  variant=earsonly shape_geomean_over_coarseonly=1.0051  turn_geomean_over_coarseonly=1.0340
VSFLIP  variant=strip    shape_geomean_over_coarseonly=0.9992  turn_geomean_over_coarseonly=1.0253
```

## Answer to the question this task exists to ask

**Does the canonical default improve shape quality? Not measurably, and not by its own mechanism.**

- `sched` shape geomean 0.9932 — a 0.7% improvement, with the sign split 3/3 across charts: −5.1% on
  `GR4APP12`, −3.1% on `US3EC08M`, +4.5% on `JP34NC8G`, and ±0.5% on the other three.
- The zero-height-evidence control does the same or better: `coarseonly` 0.9927, 5/6 charts better.
  `sched / coarseonly` = **1.0006**. The scheduler's ranking and its strip-profile ear heights add
  nothing to the shape axis over inserting 1024 P1 points and letting the Lawson flips re-triangulate.
- The isobath eye moves in the scheduler's favour on 6 of 6 charts (mean turning angle −0.03% to −6.5%),
  and `coarseonly` again reproduces almost all of it (`sched/coarseonly` 1.0026). Fragmentation is a wash
  and turns worse on `US3EC08M` (33 → 44 components).
- So: the 0.9945 RMSE promotion was RMSE noise, as the staging amendment says, **and the shape benefit
  that was supposed to justify it is not visible either**. The promotion of #153 as the `densify` default
  rests on the same magnitude as the flip control. That is a decision for the author, not a verdict this
  report can take.

## Guard axis — RMSE, stratified

`sched` geomean 0.9945 of naive, worst 1.0060, identical to the #153 corpus. Three pairs print exactly
1.0000 (`NO5D1211`, `NO5D1311`, `US5BALAF`): probe-blind, no evidence either way. Catastrophe tripwire:
only `strip` has cells above +2% (`NO5D1211` 1.0807, `US5BALAF` 1.0218), which is what blocks it.

Matched strata, `sched`, `n` and RMSE on the same soundings (naive → variant), `affected` = within 150 m
of one of the variant's own inserted vertices:

| pair | affected | untouched |
|---|---|---|
| JP34NC8G__JP54NC8H | 159: 7.907 → 7.781 | 3703: 8.532 → 8.490 |
| JP34NC8G__JP54NC8J | 132: 16.955 → 16.265 | 3485: 12.758 → 12.731 |
| GR3CFQQK__GR5QQK01 | 75: 9.557 → 8.913 | 2014: 6.154 → 6.152 |
| GR3CFQQK__GR5QQK08 | 189: 10.629 → 9.816 | 1886: 7.158 → 6.821 |
| GR4APP12__GR5V6K03 | 192: 9.084 → 8.748 | 1602: 8.103 → 8.092 |
| NO3B1208__NO5E1209 | 9: 7.655 → 6.354 | 422: 16.329 → 16.330 |
| AU439145__AU5HIN01 | 12: 3.270 → 3.343 | 337: 1.767 → 1.774 |
| US3EC08M__US5BALAE | 6: 1.336 → 0.856 | 281: 1.003 → 1.003 |
| 5 pairs with no sounding within 150 m, 2 more (AU5CPT01 5: 2.277 → 2.113, AU5HAS01 16: 1.325 → 1.327) | | |

Two facts from this table. The affected population is 0–192 of 90–3 862 truth soundings — the probe sees
almost nothing of an insertion. And the untouched stratum also moves (`JP54NC8H` 8.532 → 8.490, `GR5QQK08`
7.158 → 6.821): Lawson flips change the surface far outside the inserted point's neighbourhood, so
"untouched" is not a control for the flip effect — `coarseonly` is.

## Re-reading #152 and #153

- **#153.** Promotion was scored on RMSE 0.9945; in the new frame that number is noise and the shape axis
  puts the scheduler level with the P1 control. What the scheduler does buy is selection *safety*: the
  census-order strip path is worse than naive on two charts (`NO3B1208` +2.8% hidden-rung deviation with
  +8.1% RMSE, `JP34NC8G` +1.1%) and fragments the absent-level isobath on `US3EC08M` (93 → 116
  components). Ranked live insertion avoids that; it does not produce shape.
- **#152.** The greedy edge-split mechanism is not in this tree (branch `ds/greedy-edge-split`), so its
  corpus cannot be re-scored here. Its own report proves the insertion is surface-preserving
  (midpoint split on P1, pointwise identical), so a shape verdict was never available from that
  mechanism: 1.0010 RMSE measured flips and relaxation, not shape. The shape axis would have to score its
  relaxation half.
- **The `strip` confetti claim is only partly visible.** Hidden-rung components barely move
  (`GR3CFQQK` 233 → 243, `NO3B1208` 140 → 136, `US3EC08M` 33 → 31), the absent-level fragmentation rises
  on `US3EC08M` (93 → 116) and its hidden-rung deviation is worse on `NO3B1208` (+2.8%) — with one large
  win on `GR3CFQQK` (−8.2%). A blanket "strip is confetti" does not hold on this data; the failure is
  chart-specific, as the RMSE table already showed.

## What this axis cannot see yet

1. **Strip width is the resolution.** The median bracketed strip on these Band-3/4 charts is 0.5–3.5 km
   wide, and the hidden isobath inside it is largely underdetermined by the chart. The recon deviation
   includes spurious loops far from the charted line (JP p95 1 029 m against a 358 m mean). A height
   source that gains less than ~5% on this axis is invisible; that is not the mechanism's fault.
2. **The two directions disagree on some charts.** `GR4APP12`: recon −5.1% but ref ±0.0%. `US3EC08M`:
   recon −3.1%, ref +0.5%. The reduction is partly the removal of extra reconstruction length rather than
   a closer main line. Read the pair of columns, not one.
3. **The absent-level isobath axis carries on three charts only.** `GR3CFQQK`, `NO3B1208`, `US3EC08M` have
   truth levels missing from the coarse ladder; on `NO3B1208` the reconstruction of the 30/40 m levels is
   itself pathological (3 586 km of isobath: the surface oscillates around the level across a flat
   fjord floor), so that cell is not usable as a quality number.
4. **The flat-face census counts faces, not quality.** It falls with the number of insertions
   (`NO3B1208`: sched 165 188, coarseonly 166 959, strip 163 654 of 357 825) and says nothing about where
   the extra vertices went.
5. **One template for the shape axis is the in-chart bench on production-band charts**, where strips are
   tens of metres wide and an insertion's effect cannot hide inside the under-determination. The Band-5
   cross-band pairs convert a Band-3/4 surface and are structurally too sparse for a sharp shape verdict.

## What the harness now prints (`crossband_bench`)

| line | content |
|---|---|
| `XB axes` | which axes this run measures and the rule they feed |
| `XB flat` | flat-face census of the variant mesh |
| `XB iso` | absent-level isobath: deviation both ways and the eye (turn, comps, tiny, length) for reconstruction and truth |
| `XB guard` | RMSE split at 150 m from the variant's insertions |
| `XB holdout` | hidden-isobath bench: level, ladder, bracketed/unbracketed deviation both ways, appended Steiner count |
| `XB holdout_iso` | isobath eye of the hidden-rung reconstruction and of the charted rung |
| `XB records` | per-truth-sounding table (`--records`) the summarizer joins across variants |

`--holdout [L]` with no value, or `L = 0`, runs the shape axis at `widestHoldoutLevel`; an explicit level
overrides it. The bench measures the surface each variant actually builds: `strip_bench` gained
`StripDensify::Scheduler`, which runs the canonical scheduler on the thinned chart and carries the
scheduler's own TIN (`canonicalMesh`), not a rebuild.

Tests: `strip_bench_scheduler_holdout_measures_the_canonical_surface`,
`strip_bench_widest_holdout_level_picks_the_drawn_rung`,
`densify_canonical_evidence_filter_selects_one_source`; full suite 417/417.
