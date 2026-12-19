# BLIND_HOLDOUT_MODE12 — #161 blind hold-out comparison of placement law 0 vs 12

Audience: the author deciding whether `--sched-placement-law 12` replaces the mode-0 centroid reference.

Product placement-law default stays `0`; no promotion decision is recorded here. Base commit `15d4b64`; frozen input
`/home/localadm/projects/leadline/data-local/crossband_typed_194/`.

## Result

Mode 12 is a null result against mode 0 on the frozen #167 hold-out: both arms pass the #167 rule relative to `naive`
(`rule=MET`), but mode 12 does not beat the mode-0 reference. The paired shape geomean `mode12/mode0` is **1.0002**
(95% CI `[1.0000, 1.0005]`, more exactly `[0.99998, 1.00048]`; 1 chart better, 2 worse, 4 unchanged). Guard RMSE is
identical at logged precision on all 10 measured pairs. Only 3 of 7 coarse charts move on shape, by at most +0.11%;
the other 4 are identical in the shape and guard metrics.

## Frozen protocol

Same benchmark, flags, plot centres, pair mapping and summarizer as the #170/#167 gate
(`backlog/glm/tension_gate/REPORT.md`, `corpus_170.sh`, `backlog/glm/shape_gate/summarize_corpus_154.py`), with only
`--sched-placement-law 0` vs `12` added to the canonical scheduler arm. `--sched-placement-law` was already parsed by
`crossband_bench` through the product parameter schema; no product or default code changed. One lab-only log line was
added to `tools/crossband_bench.cpp` (`XB holdout_sched inserted=... forced=...`) so forced insertions are counted
per cell. It does not affect geometry, scoring or the summarizer.

Build and run:

```sh
cmake -S . -B build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release -j 8
OUT=backlog/glm/228/holdout_mode12 DATA=/home/localadm/projects/leadline/data-local/crossband_typed_194 \
  JOBS=3 CAP_MB=6000 bash backlog/glm/228/corpus_mode12_holdout.sh
```

Every cell of the 12 frozen pairs in `corpus/holdout.txt` ran with the exact #170 command shape:

```sh
crossband_bench --coarse "$DATA/$coarse.chart" --truth "$DATA/$truth.chart" \
  --variant naive
# or:
crossband_bench --coarse "$DATA/$coarse.chart" --truth "$DATA/$truth.chart" \
  --variant canonical --sched-placement-law 0
# or:
crossband_bench --coarse "$DATA/$coarse.chart" --truth "$DATA/$truth.chart" \
  --variant canonical --sched-placement-law 12
# common tail:
  --densify-max-depth 0 --holdout 0 --records "$records" --holdout-plot "$plot" \
  --plot-center "$center_x" "$center_y"
```

`mode0` and `mode12` used the same two input chart paths, the same `--plot-center` from
`backlog/glm/tension_gate/plot_centers.tsv`, the same 4096-point scheduler budget, and identical `ref_sample_hash` and
`steiner=4096` on all 12 pairs. `crossband_bench` builds the hold-out (widest chart rung removed) surface separately
from the full-coarse surface, so forced counts below are reported for both.

### Baseline validation against #170

Mode 0 reproduces the recorded #170 `canonical` shape and guard numbers exactly on all 12 hold-out cells: shape
geomean `0.9582`, CI `[0.9197, 0.9932]`, 6 better / 1 worse, guard geomean `0.9912`, CI `[0.9751, 0.9991]`, worst
`1.0007` (identical VERDICT line below). Normalizing paths/timings and dropping the new counter line, 10 of 12 `mode0`
logs are byte-identical to `corpus170_post196/*.canonical.txt`; on the two `US3EC08M` cells the only differences are the
absent-level (2 m) isobath eye: `recon_segs 10934 -> 10932`, `turn_deg 20.37 -> 20.34` (same for `naive`), due to the
#223 exact-level tie fix present on this base but after the recorded #170 binary. Shape and guard metrics are
unaffected.

## Per-pair results (12 pairs, 7 coarse charts)

Column `shape` is `recon_br_mean` (m, lower is better) for mode0/mode12 with the paired ratio; hidden-rung cells are
shared by pairs with the same coarse chart. `forced` is the mode-12 forced count on the holdout-thinned surface.
Guard is Band-5 SOUNDG RMSE (m) mode0/mode12 and ratio to mode0; `n=0` is the frozen JP44MONC guard-unmeasured
case.

| pair | hidden rung (m) | holdout forced | shape m: mode0/mode12 (ratio) | shape p95 m | turn deg | flat faces | guard RMSE m (ratio) |
|---|---:|---:|---|---:|---:|---:|---|
| NO3B1208__NO5D1211 | 100 | 0 | 56.767/56.767 (1.0000) | 199.278/199.278 | 20.62/20.62 | 135242/135242 | 20.983/20.983 (1.0000) |
| NO3B1208__NO5D1311 | 100 | 0 | 56.767/56.767 (1.0000) | 199.278/199.278 | 20.62/20.62 | 135242/135242 | 18.884/18.884 (1.0000) |
| NO3B1208__NO5E1209 | 100 | 0 | 56.767/56.767 (1.0000) | 199.278/199.278 | 20.62/20.62 | 135242/135242 | 17.722/17.722 (1.0000) |
| JP44MONC__JP54MONC | 5 | 6 | 118.262/118.391 (1.0011) | 463.894/463.894 | 28.24/28.24 | 13725/13727 | n=0 |
| JP44MONC__JP54MOND | 5 | 6 | 118.262/118.391 (1.0011) | 463.894/463.894 | 28.24/28.24 | 13725/13727 | n=0 |
| JP34NC8G__JP54NC8J | 20 | 0 | 380.177/380.177 (1.0000) | 1131.283/1131.283 | 26.60/26.60 | 50342/50342 | 13.060/13.060 (1.0000) |
| GR3CFQQK__GR5QQK08 | 10 | 3 | 131.513/131.528 (1.0001) | 686.366/686.366 | 18.63/18.63 | 46079/46077 | 6.762/6.762 (1.0000) |
| GR4APP12__GR5V6K03 | 100 | 0 | 121.257/121.257 (1.0000) | 313.085/313.085 | 26.17/26.17 | 28982/28982 | 8.157/8.157 (1.0000) |
| AU439145__AU5HAS01 | 5 | 2 | 152.647/152.647 (1.0000) | 599.041/599.041 | 15.82/15.82 | 295521/295521 | 1.578/1.578 (1.0000) |
| AU439145__AU5HIN01 | 5 | 2 | 152.647/152.647 (1.0000) | 599.041/599.041 | 15.82/15.82 | 295521/295521 | 1.836/1.836 (1.0000) |
| US3EC08M__US5BALAE | 9 | 1 | 198.704/198.691 (0.9999) | 616.057/616.057 | 18.78/18.78 | 301641/301642 | 1.010/1.010 (1.0000) |
| US3EC08M__US5BALAF | 9 | 1 | 198.704/198.691 (0.9999) | 616.057/616.057 | 18.78/18.78 | 301641/301642 | 1.360/1.360 (1.0000) |

## Forced insertions under mode 12

Full-coarse surface counts were measured with the same `SchedulerParams` plus `placementLaw = 12` via
`buildCanonicalSurface`; hold-out counts come from `XB holdout_sched` on the thinned surface used by the shape axis.
Both arms inserted 4096 points everywhere.

| coarse chart | full-chart forced | holdout-thinned forced | holdout pairs triggering |
|---|---:|---:|---:|
| NO3B1208 | 0 | 0 | 0 of 3 |
| JP44MONC | 2 | 6 | 2 of 2 |
| JP34NC8G | 2 | 0 | 0 of 1 |
| GR3CFQQK | 3 | 3 | 1 of 1 |
| GR4APP12 | 0 | 0 | 0 of 1 |
| AU439145 | 1 | 2 | 2 of 2 |
| US3EC08M | 4 | 1 | 2 of 2 |

On the hold-out (shape) surface, 7 of 12 pairs (5 of 7 coarse charts) trigger at least one forced vertex; 5 pairs
are null triggers with forced=0. On the full coarse surface 8 of 12 pairs trigger; JP34NC8G triggers only on the full
chart, while JP44MONC/AU439145/GR3CFQQK/US3EC08M trigger in both contexts with different counts. The same chart can
have different forced sites after the holdout rung is removed because the trigger reads live chart-TIN turn/faces.

## Verdicts and 95% bootstrap CIs (#167 rule)

Frozen `summarize_corpus_154.py`: 10 000 replicas, seed `16720261208`, shape resampled per coarse chart, guard
resampled by coarse-chart cluster. Rule requires hold-out shape CI upper bound `< 1.0`, 0 charts worse than +5%, and
guard worst `<= 1.02`.

```text
VERDICT variant=mode0 shape_geomean=0.9582 shape_ci95=[0.9197,0.9932] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9912 guard_ci95=[0.9751,0.9991] guard_worst=1.0007 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=MET
VERDICT variant=mode12 shape_geomean=0.9583 shape_ci95=[0.9198,0.9932] shape_signs better=6 worse=1 unchanged=0 of=7 shape_charts_worse_than_+5%=0 guard_geomean=0.9912 guard_ci95=[0.9751,0.9991] guard_worst=1.0007 guard_measured_pairs=10 guard_unmeasured_pairs=2 guard_probe_blind_pairs=2 rule=MET
PAIRED mode12_over_mode0 shape_geomean=1.0002 shape_ci95=[1.0000,1.0005] (exact [0.99998,1.00048]) shape_signs better=1 worse=2 unchanged=4 of=7 guard_geomean=1.0000 guard_ci95=[1.0000,1.0000] guard_worst=1.0000 measured_pairs=10
CELLS present=36 of 36 failed=0
```

The paired line is computed from the same frozen `load`/`ratio`/bootstrap functions (shape seed `16720261208`, guard
seed `16720261209`) on mode12/mode0 ratios; it is a paired delta, not a second frozen rule verdict.

## Outcome and limits

- **#161 verdict:** mode 12 formally prints `rule=MET` against `naive` exactly as mode 0 does, because the rule is
  scored against the naive baseline. It produces **no hold-out win over the mode-0 reference**: paired geomean
  `1.0002`, CI includes 1.0, 2 charts slightly worse (`JP44MONC` +0.11%, `GR3CFQQK` +0.011%), 1 slightly better
  (`US3EC08M` -0.007%), 4 unchanged; guard unchanged. It is not a promotion candidate on this evidence. Default stays
  mode 0.
- **Null pairs:** `NO3B1208` (3 pairs), `JP34NC8G`, `GR4APP12` have holdout forced=0 and identical mode0/mode12 logs
  except timing/paths. `AU439145` has holdout forced=2 but shape/guard metrics equal at logged precision.
- **Protocol difference from #232 with-answer runs:** the frozen #170 canonical arm uses budget 4096, global product
  tension heights and no `--sched-local-relax` / QP flags. Mode 12 was developed with local relaxation and larger
  hidden-site budgets, so the small forced counts (1–6 vertices, 0.02–0.15% of the 4096-point budget) and near-null
  surface deltas here are specific to the frozen promotion arm, not a re-test of mode 12 under the #232 command.
- **Limits:** the frozen hold-out reuses coarse charts with `tune`; JP44MONC has no overlapping truth soundings;
  hidden-isobath metrics are blind hold-out measurements. No x-ray/crop inspection was needed to explain a pair
  because every changed cell is identified by its forced count and differs by <=0.11% on shape.
- **Checks:** Release `leadline_tests` 595 passed, 0 failed; `clang-format --dry-run --Werror` clean on
  `tools/crossband_bench.cpp`; `scripts/lint.sh tools/crossband_bench.cpp` has no C++ files in its globs.
- Raw outputs and summaries: `backlog/glm/228/holdout_mode12/` (`summary_holdout.md`, `summary_holdout.tsv`, 36 cells).
