# 223 — Exact-level sounding plateau spikes on JP44 hidden-10 contour

> Completed 2026-12-18: contour tie fix in `src/contour_tin.cpp`; `unexc50` 4 → 1. The remaining 76.5° corner moved to #228. See `backlog/glm/223/LEDGER.md`.

- Stage: 4 product surface / contouring + opt-in scheduler
- Source: follow-up of `#216` (`backlog/glm/216/LEDGER.md`, committed `9a7ce68`)
- Size: one agent-day
- Files: `src/contour_tin.cpp` or `src/interpolate/insert_scheduler.*` / `src/interpolate/insert_generators.*`,
  `tests/contour_tin_test.cpp`, `tests/insert_scheduler_test.cpp` / `tests/local_relax_test.cpp`

## Measured defect
On the frozen JP44MONC hidden 10 m run of `#216` (`--sched-budget 16384 --sched-need-gain 10`,
`--sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp`):
- `iso_quality --loops` reports `0` closed loops, but `unexc50 = 4`, `maxUnexc10 = 180.0°`;
- the `93°` turn at `(11136.2,11839.3)` (target `< 50°`), `104°` at `(10095.3,12285.8)` and `180°` at
  `(9817.1,14056.7)` are exact-level (`z = 10.0`) soundings connected by base-TIN edges whose both
  endpoints equal the holdout level. `contourLevel` (strict straddle with `z >= level`, `kTieOffset`)
  emits near-exact segments along those edges; the plot segments show `(9817,14057)->(10138,14785)` and
  `(10095,12286)->(11136,11839)` directly.
- Scheduler audit: the frozen command inserts no free node within 600 m of `(9817,14057)` (nearest
  `603.4 m`, `z = 9.77`, bracket `[5,20]`), so no free vertex shares those triangles and local
  relaxation cannot change them. `#204` removed the same artifact only by dense insertion
  (`--tension-max-spacing 100`), which changed the scheduler mesh.

## What to do
1. Reproduce with the exact `#216` command in `backlog/glm/216/LEDGER.md`;
   `data-local/inverse216_run/final3_jp44/plot.tsv` has the exact-level PLAN segments.
2. Choose between, and measure:
   - an opt-in-QP-only scheduler rule that seeds a free node in faces whose edge joins two exact-level
     flat soundings (or whose vertices are plateau soundings), preserving the product default #161; or
   - a contour tie-rule refinement in `contour_tin.cpp` for an edge with both endpoints exactly at
     level and a third off-level vertex, without breaking exact reproduction of constrained source
     contours (`contour_exact_edge_is_the_level_intersection`,
     `contour_vertex_on_level_emits_non_degenerate_tie_segment`, `#151` continuity).
   Do not weaken `#151` (`dangling_interior_ends == 0`) or `isobath_on_land == 0`.

## Check sounding
- JP44MONC hidden 10 m (`ref_sample_hash=728a922beb8e30dd`): spike at `(11136.15,11839.27) < 50°`,
  `unexc50 <= 1` (currently 4), `0` closed 10 m loops at `(10095,12286)` and `(9820,14060)`, local
  `ref→rec` max `<= 813.6 m` (currently unchanged).
- GR4APP12 hidden 30 m (in-band, bracket 20/50): no regression vs the recorded baseline (`#216` QP
  `recon_br_mean 130.6 / p95 628.7` vs canonical without QP `130.5 / 625.3`); all Debug tests green;
  product default x-ray unchanged (`#161`). No hidden-isobath gate above 50 m depth (`AGENTS.md`
  depth band; the 100 m tables in `#203`/`#215`/`#216` are history).

Record the chosen fix + before/after in `backlog/glm/223/LEDGER.md` and `DECISIONS.md`; close this ticket
rather than leaving the measurement only in `#216`.
