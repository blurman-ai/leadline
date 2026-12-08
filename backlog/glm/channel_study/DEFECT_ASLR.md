# DEFECT: address-dependent (ASLR) nondeterminism in the probe / strip pipeline

Found 2026-12-07 during the channel study (backlog/glm/channel_study/REPORT.md).

## Symptom (measured)

`naive_worst_probe data/enc/crossband/US3EC08M.chart --step 25 --no-fused --tension` (SAME binary, SAME
flags) gives different outputs from run to run:

| protocol | runs | recon_br_mean | ref_br_mean |
|---|---|---:|---:|
| plain (ASLR on) | 4 | 170.07, 170.15, 171.41, 171.41 | 253.72, 253.78, 255.38, 255.38 |
| `setarch -R` (ASLR off) | 2 | 170.07, 170.07 (byte-identical) | 253.72, 253.72 |

With `--tension-thalweg 1.0`: 174.26 vs 175.27 (two plain runs). So the run-to-run spread of the recon
mean is up to ~1.3 m on US3EC08M.

Per-cell wobble of the plain `tension` variant, deterministic run (`runs/base2`) vs an ASLR-on run
(`runs/baseline`), same computation:

| cell | recon Δ (m) | note |
|---|---:|---|
| US3EC08M (probe) | +0.08 (this pair; up to 1.34 across all runs) | largest |
| US3EC08M__US5BALAD | −1.17 | p95 −4.3 |
| JP34NC8G (probe / pair) | +0.42 / −0.35 | ref −0.54 / −0.79 |
| GR4APP12 / GR3CFQQK (probe) | −0.18 / +0.15 | |
| GR3CFQQK__GR5QQK01 | +0.06 | ref_p95 −4.7 |
| AU439145, GR4APP12__GR5V6K02, all 7 focus charts | 0.00 | byte-identical |

Band-5 guard metrics (`p95_over`) were identical in all four measured pairs.

## Localization (root cause NOT found)

- With ASLR disabled the output is byte-identical across runs -> some decision depends on heap
  addresses (tie-breaking / iteration order that follows pointer values).
- Plain `grep` found no chrono/rand/`std::unordered_*` in `validate/strip_bench.cpp`,
  `interpolate/strip_refine.cpp`, `interpolate/insert_scheduler.cpp`, `interpolate/insert_generators.cpp`.
- The committed determinism test passes: the defect does not show on the small fixtures; it needs a
  large chart (US3EC08M ~180k nodes, JP34NC8G).
- Not introduced by this study: the two compared runs differ only in ASLR, same binary.

## Mitigation used by this study

`run_capped.sh` execs every measured cell under `setarch -R` (all cells of tags `base2`, `gate300*` and
later are byte-comparable). Cells of the first snapshot `runs/baseline` were ASLR-on: treat their
hidden-isobath means on the big charts as ±1.3 m.

## Suggested fix path

1. Bisect the chain `runStripBenchmark -> stripRefine -> insert scheduler -> buildTensionSurface` by
   dumping each stage and diffing two plain runs of US3EC08M.
2. Look for ordering that follows addresses (containers keyed by pointers, equal-key priority queues,
   sort comparators without a full tie-break).
3. Add a determinism test on a committed large crop once fixed.
