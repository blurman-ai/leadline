# 213 — Per-vertex tension length: `L_t(x) = clamp(c · w(x), …)` instead of the global `tensionScale × medianEdge`

- Stage: 4 (§1.1 control change)
- Module: INTERPOLATE (`src/interpolate/tension_surface.*`)
- Complexity: medium — one control changes from a global scalar to a per-vertex field; one bench lane
- Size: at most one agent-day
- Depends on: #205 (closed: the local bracket-strip width is the governing scale)
- Blocks: any promotion of `tensionScale` on the #167 hold-out split (needs a rule that transfers)
- Related: **#212** (the same worst-case growth of `d0` max on GR4APP12 between ts 2.5 and 10, filed
  independently) — whoever takes one should read both; a per-vertex `L_t` is one of the candidate cures for
  the overshoot #212 measures.
- Filed: 2026-12-14 (from #205, `backlog/glm/205/LEDGER.md` §H2 and open question 1)
- Executor: agent (research + opt-in flag; the product default flips only through #161)
- Closed: 2026-12-14 — ledger `backlog/glm/213/LEDGER.md`; tables `backlog/glm/213/*.tsv`

## What to build

`--tension-scale-field on` (opt-in, default off, product default untouched): the biharmonic tension length
becomes a per-vertex quantity

    L_t(x) = clamp(c · w(x), k_min · medianEdgeM, k_max · medianEdgeM)

where `w(x)` is the local distance from the vertex to the two source contours bracketing the level it
interpolates — already available per vertex as the density field the ODT seeding uses
(`buildDensityField` in `src/interpolate/tension_surface.cpp`) and as the strip brackets the clamp step
already reads. The scalar `tensionScale` keeps its meaning for the product path until #161.

## Why (промер from #205, `backlog/glm/205/LEDGER.md`)

`L_t = tensionScale × medianEdgeM` is one global scalar per solve. Base vs `ts = 10`, sample by sample on
the #167 tune split: the effect of the same tension change rises with the **local** strip width at the
sample — mean |Δdev| per width bin 0–250 m … > 5 km: GR4APP12 `1 / 3 / 6 / 18 / 32` m, JP34NC8G
`0 / 2 / 7 / 24 / 70 / 107` m; 75–92 % of the total change sits in samples wider than the chart's own p50;
the relative effect rises too (GR4APP12 0.02 → 0.27 of the sample's own deviation). Chart constants do not
order the response (largest gain JP34NC8G and largest damage GR4APP12 sit on adjacent `medianEdge`; the
largest `medianEdge` chart is the least sensitive), and the two #201 sites — GR4APP12 100 m bend at local
width 2135 m, JP44MONC 10 m shelf at 10 531 m — want `L_t/w` 0.097 and 0.080.

## Промер and DoD

- **Check sounding:** `bash backlog/glm/205/scripts/sweep.sh backlog/glm/205/scripts/pairs_tune.txt <TAG>
  --tension-scale-field on [--tension-field-c <c>]` then
  `python3 backlog/glm/205/scripts/summ.py data-local/205/<TAG>`.
- **DoD:** on the 5 tune charts, for `c ∈ {0.05, 0.07, 0.09}`: no chart's crop gate is worse than at the
  product default, the whole-chart direction-1 mean is within 2 % of the default on every chart, and at
  least one of the two #201 site crops improves (`iso_quality --chart GR4APP12.chart --holdout 100 --plot-center
  30807.44 36365.42`, `--chart JP44MONC.chart --holdout 10 --plot-center 11136.15 11839.27`) without
  creating a new unexcused break above 50° at the other.
- **Kill:** if no `c` meets the DoD, record which chart fails and why (structural `maxStickTurn` /
  `wiggleRatio` failures are expected and must be named as such, not counted against the rule), and stop.
- One blind pass on the #167 hold-out split after the tune-side choice; no promotion in this ticket.

## Guards

- Default off; the product default changes only with both #161 artifacts (hold-out gate + dated DECISIONS).
- Per-vertex `w(x)` must be derived from **chart** content, never from the reconstruction, so the rule stays
  answer-free.
- Determinism: same chart + same parameters → byte-identical records (`ref_sample_hash` check).


---

## Outcome (2026-12-14) — DoD kill, field stays opt-in

Implemented `--tension-scale-field` (default off) and `--tension-field-c` (default 0.07), with
`L_t(x) = clamp(c · w(x), 0.5 · medianEdgeM, 10.0 · medianEdgeM)`. `w(x)` is the local bracket-strip width
from `LevelLines` on the solve chart at the vertex's original-chart TIN P1 level (`trueP1`), never from
the reconstruction. The harmonic term uses per-vertex coefficient `a_i = boost_i / L_t(x_i)^2` on
symmetric edge-averaged cotan weights; the biharmonic term is unchanged. Vertices outside the ladder
keep the scalar `tensionScale · medianEdgeM`.

**No `c ∈ {0.05, 0.07, 0.09}` met the DoD** — the whole-chart direction-1 mean moved outside 2 % on
AU439145, GR4APP12, JP34NC8G and US3EC08M at every `c` (best `c = 0.09`: +4.8 / +12.0 / +2.2 / +2.3 %;
GR3CFQQK +0.5 %); crop verdicts stayed unchanged except AU's reason list grew `maxStickTurn` →
`maxTurn10,maxTurn3,maxStickTurn` (verdict FAIL before and after). The #201 site criterion is partly met:
JP44MONC 10 m worst unexcused 115.9 → 102.4° (5 → 3 breaks) at c=0.09, GR4APP12 stays `unexc50 = 0` but
its site crop turns PASS → FAIL(maxStickTurn). Blind #167 hold-out confirms mixed: NO3B1208 4 → 0 and
JP44MONC 19 → 3 unexcused breaks, but means +2.2…+12 % on the five shared charts and AU worst unexcused
53.1 → 61.3°. No promotion (#161); product default untouched.

`headline_stage4` c=0.09 curves the #212 overshoot part-way: `trench_80` RMSE 1.294 → 1.052 m (naive
0.973), >2 m cells 10.3 → 6.6 % (naive 5.4); GR3/GR4 RMSE worsens 5.73 → 6.66 / 3.02 → 3.81 m against
naive 6.92 / 4.21. `iso_quality --iso` shows GR4 unsupported loops 9 → 3 but unexcused breaks 7024 → 7101.

## How it works

- `src/interpolate/tension_surface.{h,cpp}`: `TensionSurfaceParams::tensionScaleField` /
  `tensionFieldC`; `solveAndClampDepths` passes `trueP1` as `SolveHeights::zChart`;
  `tensionFieldGraph` builds `LevelLines` once, computes `w(x)` with `strip_detail::stripWidthM` for the
  `rungPairAt` pair of `zChart`, clamps `c · w(x)` to `[0.5, 10] · medianEdgeM`, combines the optional
  #204 flat-sounding boost, and scales the harmonic cotan graph by `boost / L_t^2`; `epsHarm = 1`.
  `TensionSurfaceStats` records `tensionFieldNodes`, `tensionFieldFallbackNodes` and min/median/max L_t.
- `src/params/param_schema.cpp`: new bool row `--tension-scale-field` and double row
  `--tension-field-c`; boolean CLI flags now accept an optional `on/off/true/false/1/0` word after the
  flag. New declared rows move canonical/tension params hashes to `00e86fc49583a135` /
  `fb2022a1aa1bab09`; the default surface is unchanged (`base213` reproduces #205 base byte-for-byte on
  every tune chart).
- `tests/tension_surface_test.cpp`: `tension_surface_scale_field_is_opt_in_deterministic_and_answer_free`
  (default off, deterministic repeat, c changes output, changing free-node proposal heights leaves the
  chart field min/median/max identical). `tests/param_schema_test.cpp`: bool `on/off` parsing, `c`
  parsing, updated hashes.

## Diagnostics

- `LL_DIAG` prints `DIAG tension L_t=<median field> ... field=1 c=<c>` and
  `DIAG tension_field nodes=... fallback=... min=... median=... max=... c=...` per solve.
- Reproduce tune/sites/holdout/headline/x-ray from `backlog/glm/213/LEDGER.md`; raw tables in
  `backlog/glm/213/{tune,holdout,sites,headline,iso_xray}.tsv`.
- Unit check sounding: `./build/release/leadline_tests` → all 555 cases pass; `scripts/check.sh` green.
