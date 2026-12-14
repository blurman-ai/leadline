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
