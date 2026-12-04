# #155 — Oracle calibration of the shape axis

Audience: the maintainer deciding whether the next insertion work should buy better placement, denser constraints, or better height provenance.

## Verdict

**World: density-limited.** The oracle is not blind, but small absolute budgets do not move the shape axis much. Across the six-chart corpus, normalized bracketed reconstruction deviation is:

| budget | geomean(oracle / naive) | mean reduction |
|---:|---:|---:|
| 256 | 0.904 | 9.6% |
| 1024 | 0.602 | 39.8% |
| 4096 | 0.386 | 61.4% |
| 16384 | 0.276 | 72.4% |

The instrument responds strongly once the hidden rung is sampled densely enough. It does **not** show the height-limited signature of a large collapse already at 256–1024 points. GR4APP12 is the exception: it is the shortest and least fragmented rung, reaches a 244 m mean sample spacing at budget 1024, and collapses there. The long, fragmented rungs need much denser sampling.

This is a measured oracle ceiling, not a pure height-source ceiling: the exact-level extraction hazard below leaves a reverse-direction coverage floor even with perfect input.

## Corpus

Command:

```sh
JOBS=6 bash backlog/glm/oracle_155/corpus_155.sh
```

The corpus used `build_rel/crossband_bench`, first Band-5 truth pair for each coarse chart, automatic widest holdout, default 10 m deviation sampling, and 30 cells: 24 oracle cells plus 6 naive controls. All 30 completed; no failed cells and no oracle collisions (`skipped=0` in every oracle cell). Oracle soundings used a +0.0001 bracket-width tie offset (for example 100.015 m for the 50/200 m bracket).

Machine-readable output:

- `corpus155/summary.tsv`
- `corpus155/summary.md`
- raw stderr logs `corpus155/*.txt`

### Bracketed reconstruction deviation, mean metres

| chart | naive | 256 | 1024 | 4096 | 16384 | 16384/naive |
|---|---:|---:|---:|---:|---:|---:|
| JP34NC8G | 358.15 | 319.36 | 232.06 | 195.10 | 172.25 | 0.481 |
| GR3CFQQK | 263.93 | 262.53 | 243.54 | 197.07 | 181.43 | 0.687 |
| GR4APP12 | 141.37 | 97.25 | 18.82 | 5.88 | 4.10 | **0.029** |
| NO3B1208 | 52.95 | 53.16 | 58.95 | 47.70 | 15.96 | 0.301 |
| AU439145 | 150.75 | 142.30 | 121.14 | 92.90 | 82.17 | 0.545 |
| US3EC08M | 199.84 | 188.12 | 133.32 | 69.80 | 55.67 | 0.279 |

### Reverse deviation, mean metres

`ref_br` samples the true hidden rung and measures distance to the reconstruction, so it is the coverage/recall direction.

| chart | naive | 256 | 1024 | 4096 | 16384 |
|---|---:|---:|---:|---:|---:|
| JP34NC8G | 373.96 | 230.07 | 94.80 | 53.91 | 49.80 |
| GR3CFQQK | 119.14 | 99.19 | 76.14 | 64.14 | 63.41 |
| GR4APP12 | 130.43 | 80.70 | 19.88 | 11.85 | 11.17 |
| NO3B1208 | 84.97 | 88.38 | 101.76 | 67.81 | 30.22 |
| AU439145 | 78.68 | 71.59 | 42.01 | 16.77 | 13.21 |
| US3EC08M | 265.46 | 214.74 | 132.23 | 86.97 | 81.60 |

### Densest-budget ceilings and knees

Approximate hidden-rung length is `16384 × mean spacing`; the sampler uses one global even arc-length spacing over all hidden-line components.

| chart | rung length km | spacing at 16384, m | ceiling ratio | knee budget |
|---|---:|---:|---:|---:|
| JP34NC8G | 595.5 | 36.35 | 0.481 | 1024 |
| GR3CFQQK | 612.6 | 37.39 | 0.687 | 4096 |
| GR4APP12 | 249.5 | 15.23 | 0.029 | 1024 |
| NO3B1208 | 3731.6 | 227.76 | 0.301 | not reached before 16384 |
| AU439145 | 490.4 | 29.93 | 0.545 | 4096 |
| US3EC08M | 1329.7 | 81.16 | 0.279 | 4096 |

Knee definition used here: the first budget reaching at least half of the reduction eventually measured at 16384. This is a comparative corpus knee, not a claim that improvement stops there. NO3B1208 is still improving sharply at 16384; its rung is so long that even the densest cell has only 228 m mean spacing.

## Exact-level extraction hazard

The hazard is real and is in extraction topology, not an artifact invented by the deviation metric.

Minimal manual TIN probe: one triangle with depths `(10, 10, 11)` at level 10 produces **zero** segments. Changing only the first depth to `9.999` produces one segment; `10.001` again produces zero. This follows directly from the production strict `z < level` test: exact-level vertices are classified with the deep/non-shallow side, and an edge between two exact or deeper vertices never straddles.

Real-data instance at GR4APP12's persistent worst reverse-deviation site `(13402.5, 2701.9)`:

- nearest oracle sample at budget 16384 is about 3.2 m away;
- that oracle vertex has five incident edges: two to equal-depth oracle vertices and three to deeper vertices (128, 200, 200 m);
- it has zero shallow neighbours and therefore zero straddling edges;
- no contour segment can pass through that perfectly placed oracle point.

The corpus therefore uses a small positive tie offset, `+0.0001` of the bracket width. This is a tie-avoidance convention, not a repair of the underlying plateau topology.

Sensitivity on GR4APP12, budget 4096, 25 m strip-lab sampling:

| oracle offset | oracle depth, m | recon mean, m | ref mean, m |
|---:|---:|---:|---:|
| exact | 100.000 | 5.575 | 12.641 |
| +0.0001 × bracket | 100.015 | 4.315 | 12.950 |
| −0.0001 × bracket | 99.985 | 20.161 | 24.518 |
| −0.001 × bracket | 99.850 | 22.367 | 26.805 |

The controlled curvy fixture has the opposite sign preference for reverse deviation: exact gives recon/ref `0.262/11.091` m, +0.0001 gives `0.305/11.125`, and −0.0001 gives `0.107/1.839`. There is no universally correct constant sign. Larger offsets degrade the curvy fixture. These sign-dependent outcomes are consistent with a triangulation/plateau artifact rather than a physically meaningful height offset.

An exploratory alternating-sign probe was also tried and then discarded: at GR4APP12 budget 16384 it collapsed reverse mean deviation to about 0.8 m, but produced 1981 reconstruction components versus 19 reference components. It converts the coverage failure into contour noise, so it is not a valid oracle mode.

## Visual inspection

Final inspected gates, budget 4096 with the corpus tie offset:

- `gates/155_gr4app12_oracle4096.png`
- `gates/155_gr4app12_oracle4096_gap.png`

The first gate shows long sections where the red reconstruction overlays the held-out truth through the oracle chain. The second is centred on the persistent reverse-deviation gap. There the reconstruction forms a triangular bypass around part of the green truth line instead of covering it, matching the no-straddling-edge diagnosis above.

## Interpretation for the next task

1. Do not conclude that the shape metric is blind. Perfect positional information moves it strongly once sampling is dense enough.
2. Do not spend the next insertion effort only on height provenance. At practical budgets the binding constraint is positional density along long, fragmented hidden rungs.
3. Treat reverse-direction deviation cautiously until exact-level contour extraction is fixed. It currently measures both true missing coverage and plateau-topology dropout.
4. The most useful follow-up instrument is a small exact-level extraction probe suite, not a larger oracle budget scan.

## Validation

- Debug tests: `2/2` passed, including `strip_bench` oracle tests (`ctest` runtime 119 s in the final phase-2 run).
- Lint on `src/validate/strip_bench.*` and `tests/strip_bench_test.cpp`: clang-format, cppcheck, and lizard all green.
- `archcheck --duplication src`: 64 pairs, unchanged from the pre-task baseline.
- Corpus: 30/30 cells present, 0 failed, 0 oracle collisions.
- Commits so far: phase 1 `ff23f13`; phase 2 `be01efe`. Phase 3 is this report/corpus commit.

## Remaining uncertainty

- `recon_br` is a precision direction: reconstruction gaps do not penalize it directly. The extraction dropout can therefore make oracle precision look better while `ref_br` retains the missing coverage.
- The densest measured ceilings are not pure height ceilings. Finite spacing, multi-component rung complexity, and extraction dropout all contribute.
- Only one Band-5 truth member per coarse chart was used, matching the corpus requirement; the result is a shape-axis calibration, not a band-pair uncertainty estimate.
