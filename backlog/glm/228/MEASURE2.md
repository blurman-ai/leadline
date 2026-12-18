# MEASURE2 — #228 remaining equal-budget matrix

> Hidden-isobath numbers are **with answer** (hidden isobath visible to the scorer), BRIEF §7.
> Frozen inputs: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Tree: thread worktree at base `2ed1057`; Release build with labs (`-DLEADLINE_BUILD_LABS=ON`).
> Product default unchanged (`--sched-placement-law` absent or 0); nothing promoted.
> Raw outputs: `tmp/228_measure2/` (ignored).

## Commands

Product x-ray (both charts, laws 0, 3, 5):
```
leadline densify <chart>.chart out.iso 1.0 50 --surface canonical --sched-budget 4096 \
  --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --sched-placement-law N
iso_quality --iso out.iso --chart <chart>.chart --worst 0
```

GR4APP12 hidden 30 m (the `#216` QP command with `--holdout 30`; `--plot-center` moved to a
hidden-30 m source-break crop because the `#216` 100 m center `30807.4357 36365.4212` gives an
empty 1600 m plot window for the 30 m curve; bench metrics are unchanged by plot center and match
`#223` exactly at the original center):
```
crossband_bench --coarse GR4APP12.chart --truth GR4APP12.chart --holdout 30 --sample-step 25 \
  --densify-max-depth 0 --variant canonical --sched-budget 32768 --sched-width 0.025 \
  --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp \
  --plot-center 29788.2 35392.4 --holdout-plot plot --holdout-records rec \
  --sched-placement-law N
iso_quality --chart GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 plot
iso_quality --chart GR4APP12.chart --holdout 30 \
  --bbox 28988.20,34592.40,30588.20,36192.40 --loops plot
```
Crop bbox is the 1600 m plot window (`META x0,y0,x1,y1`) around `29788.2 35392.4`; `#223` gave no
bbox for the 30 m run. Local `ref→rec`: every 25 m along REF segments in the crop (both segment
ends), distance to the nearest RECON segment (`n=322` samples here).

JP44MONC hidden 10 m and GR4APP12 hidden 30 m scale sensitivity: the frozen `#216` commands above
(JP44MONC `--coarse JP44MONC.chart --truth JP54MONC.chart --holdout 10 --plot-center 11136.15
11839.27 --sched-budget 16384 --sched-need-gain 10`, same relax flags, no `--sched-width` /
`--sched-spacing-width` / `--no-sched-profile`) plus `--sched-placement-law N` and optionally
`--sched-local-scale`; `iso_quality` crop for JP44MONC is the recorded bbox
`7136.15,7839.27,15136.15,15839.27`.

## 1. Product x-ray (`--sched-budget 4096`, canonical + QP relax)

| chart | law | inserted | unexcused | closed loops | unsupported | level_mark | deg. segs | max unexc turn | #151 dangling/land | wall (s) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---|---:|
| JP44MONC | 0 ref | 4096 | 1 477 | 177 | 28 | 19 | 791 | 175.7° | 0 / 0 | 2.35 |
| JP44MONC | 3 cavity | 4096 | 1 537 | 230 | 76 | 21 | 720 | 179.1° | 0 / 0 | 14.48 |
| JP44MONC | 5 hybrid | 4096 | 1 416 | 172 | 26 | 19 | 804 | 170.8° | 0 / 0 | 5.71 |
| GR3CFQQK | 0 ref | 4096 | 10 817 | 1 034 | 47 | 3 | 3 102 | 167.7° | 0 / 0 | 16.44 |
| GR3CFQQK | 3 cavity | 4096 | 11 146 | 1 088 | 56 | 5 | 3 054 | 177.1° | 0 / 0 | 28.40 |
| GR3CFQQK | 5 hybrid | 4096 | 11 153 | 997 | 33 | 3 | 3 100 | 172.7° | 0 / 0 | 23.80 |

**Noise floor flag.** The `#231` chord-control spread is −55 … +75 unexcused breaks per chart.
- JP44MONC: law 3 is **+60 (worse)** and inside that range; law 5 is **−61** (worse on loops,
  unsupported, deg. segs; better by only 61 breaks, 6 breaks beyond the −55 edge of the observed
  spread). Law 5 beats reference here by a few percent, not a clear gain.
- GR3CFQQK: law 3 is **+329 (worse)** and law 5 is **+336 (worse)**, far outside the noise floor in
  the wrong direction.
- Therefore there is no product x-ray gain from modes 3/5 at these two sites; hybrid 5 beats
  reference only marginally on JP44MONC and loses clearly on GR3CFQQK.

## 2. GR4APP12 hidden 30 m (`--sched-budget 32768`, crop bbox `28988.20,34592.40,30588.20,36192.40`)

| law | inserted | `recon_br` n / mean / p95 (m) | `recon_un` mean (m) | crop RECON segs | unexc50 | maxUnexc10 | spikes50 | local `ref→rec` mean / p95 / max (m) | closed loops | wall (s) |
|---|---:|---|---:|---:|---:|---:|---:|---|---:|---:|
| 0 ref | 32768 | 21792 / 130.635 / 628.749 | 183.635 | 214 | 1 | 62.90° | 1 | 15.873 / 34.274 / 132.506 | 0 | 24.74 |
| 5 hybrid | 32768 | 21809 / 130.738 / 625.728 | 185.659 | 214 | 1 | 62.90° | 1 | 15.873 / 34.274 / 132.506 | 0 | 110.08 |

Law 0 reproduces `#223` exactly (`recon_br_n=21792`, mean `130.635`, p95 `628.749`, `comps=29`,
`turn_deg=20.11`). In this crop the 30 m RECON segments are byte-identical between law 0 and law 5;
globally law 5 moves the bench mean +0.10 m (130.738) and p95 −3.0 m (625.728).

## 3. `--sched-local-scale` sensitivity

| site | law | local-scale | inserted / steiner | `recon_br` mean / p95 (m) | crop unexc50 / maxUnexc10 | local `ref→rec` mean / p95 / max (m) | closed loops | wall (s) |
|---|---:|---:|---|---|---|---:|---:|---:|
| JP44 hidden 10 m | 0 ref | off | 16384 / 16384 | 144.375 / 520.758 | 1 / 76.54° | 201.671 / 417.108 / 513.315 | 0 | 15.82 |
| JP44 hidden 10 m | 0 ref | on | 6039 / 4498 | 126.473 / 455.713 | 2 / 78.90° | 201.476 / 417.108 / 510.352 | 0 | 5.20 |
| JP44 hidden 10 m | 5 hybrid | off | 16384 / 16384 | 143.623 / 537.578 | 4 / 134.95° | 273.076 / 870.719 / 1067.334 | 1 | 39.75 |
| JP44 hidden 10 m | 5 hybrid | on | 7576 / 5684 | 131.035 / 471.509 | 5 / 98.30° | 209.019 / 416.930 / 478.650 | 1 | 10.95 |
| GR4 hidden 30 m | 0 ref | off | 32768 / 32768 | 130.635 / 628.749 | 1 / 62.90° | 15.873 / 34.274 / 132.506 | 0 | 24.74 |
| GR4 hidden 30 m | 0 ref | on | 27185 / 23335 | 135.083 / 664.224 | 4 / 84.74° | 14.580 / 33.611 / 151.256 | 0 | 21.02 |
| GR4 hidden 30 m | 5 hybrid | off | 32768 / 32768 | 130.738 / 625.728 | 1 / 62.90° | 15.873 / 34.274 / 132.506 | 0 | 110.08 |
| GR4 hidden 30 m | 5 hybrid | on | 32768 / 32689 | 132.132 / 636.208 | 1 / 96.96° | 14.974 / 32.866 / 150.222 | 0 | 53.38 |

- `--sched-local-scale` changes the scheduler scale enough that some arms do not fill the cap
  (JP44 law 0: 6 039 inserted; JP44 law 5: 7 576; GR4 law 0: 27 185), so those arms are equal-cap
  but not equal-point-count comparisons.
- JP44 hidden 10 m: the ranking does not change — reference is better on `unexc50` (2 vs 5),
  `maxUnexc10` (78.9° vs 98.3°), `recon_br` (126.5 vs 131.0 m), local mean (201.5 vs 209.0 m) and
  loops (0 vs 1) both with and without the flag. The flag improves law 5's own absolute numbers
  (mean 143.6 → 131.0 m, max turn 134.95° → 98.30°, local max 1067 → 479 m) but not its ranking.
- GR4 hidden 30 m: the ranking flips on `recon_br`/`unexc50` (law 5 on: 132.132 / 636.208 m and
  unexc50=1 vs reference on: 135.083 / 664.224 m and unexc50=4), but reference on inserted 5 583
  fewer points and law 5 on still has the worse `maxUnexc10` (96.96° vs 84.74°); both off arms are
  near-identical (law 0 slightly better mean, law 5 slightly better p95).
