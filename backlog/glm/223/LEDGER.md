# LEDGER — #223 Exact-level sounding spikes on JP44 hidden 10 m

> Hidden-isobath numbers are **with answer** (the hidden 10 m isobath is visible to the scorer), BRIEF §7.
> Frozen inputs: `data-local/crossband_typed_194/`. Raw runs: `data-local/r223/` (not committed).
> Base = `origin/master` at `1f71227`; fix = the tie rule in `src/contour_tin.cpp` (this ticket).

## Diagnosis

The `#216` plot showed the reconstructed 10 m line running from `(9817,14057)` to `(10138,14785)` to
`(10865,14947)` and back again: a zero-width tongue along a chain of `z = 10.0` soundings. Each sounding in the
chain had only shallower off-level neighbours, but the chain touched deeper water at one end. The old tie
(`z >= level` is "above" for every vertex) put the whole chain on the deep side, so the walk drew both faces
along each chain edge: a there-and-back sliver with a 180° turn at the tip. `(10095,12286)` was the same shape.

A first attempt classified a whole exact-level component by its neighbours. It changed nothing, because every
component touched deeper water somewhere. The tie has to be decided per vertex.

## Fix

Per-vertex symbolic side (`vertexBelowLevel`): an exact-level vertex that is not on a chart constraint and
whose off-level neighbours all lie below is classified below; everything else keeps the old tie. Each vertex
has one sign in every face, so the walk stays a closed 1-manifold (#151). On an edge whose ends are both exactly
on the level but got different sides, the crossing is pinned next to the end classified above. Constrained
vertices keep the old tie, so source contours are reproduced as before.

Option 1 of the ticket (seed a free node near the plateau in the opt-in scheduler) was not needed for the
spikes and was not built.

## JP44MONC hidden 10 m, frozen `#216` command

`crossband_bench --coarse JP44MONC.chart --truth JP54MONC.chart --holdout 10 --sample-step 25
--densify-max-depth 0 --plot-center 11136.15 11839.27 --sched-budget 16384 --sched-need-gain 10
--variant canonical --sched-local-relax --sched-local-relax-chart-bracket --sched-local-relax-qp`,
then `iso_quality --chart JP44MONC.chart --holdout 10 --bbox 7136.15,7839.27,15136.15,15839.27 [--loops]`.
`ref_sample_hash=728a922beb8e30dd` in both runs.

| run | `spikes50` | `unexc50` | `maxUnexc10` | closed loops | `recon_br` mean / p95 (m) | `recon_un` mean (m) | local `ref→rec` mean / p95 / max (m)* |
|---|---:|---:|---:|---:|---|---:|---|
| base | 4 | 4 | 180.00° | 0 | 149.3 / 549.8 | 138.4 | 224.9 / 468.5 / 619.3 |
| **fix** | **1** | **1** | **76.54°** | 0 | **144.4 / 520.8** | **100.5** | **209.3 / 417.1 / 513.1** |

\* sampled every 25 m along the REF segments of the plot crop, distance to the nearest RECON segment. This is
not the `#216` LEDGER sampler (which gave 289.5 / 655.0 / 813.6 on the same run), so compare the two rows
only with each other.

Targets: `unexc50 <= 1` met; `0` closed 10 m loops met; local `ref→rec` max no worse (it is better).
**Not met:** the turn at `(11136.15,11839.27)` is now `76.5°` (was `93°`; target `< 50°`). The line passes
through that `z = 10.0` sounding between two long straight plot segments (≈690 m and ≈1220 m). This corner is
in the piecewise-linear level set itself, not a tie artefact. Only more free vertices near the sounding can
round it, so it is carried to #228 as a check site.

## Product x-ray (`leadline densify <chart> <out.iso> 1.0 50`, `iso_quality --iso`)

| chart | run | unexcused | max turn | closed loops | pinched | degenerate segs | dangling / land |
|---|---|---:|---:|---:|---:|---:|---|
| GR4APP12 | base | 7024 | 175.9° | 699 | 1 | 693 | 0 / 0 |
| GR4APP12 | fix | 7024 | 175.9° | 699 | 1 | 674 | 0 / 0 |
| AU439145 | base | 5712 | 180.0° | 859 | 1 | 2462 | 0 / 0 |
| AU439145 | fix | 5711 | 173.1° | 859 | 0 | 1774 | 0 / 0 |
| JP44MONC | base | 723 | 180.0° | 208 | 1 | 582 | 0 / 0 |
| JP44MONC | fix | 722 | 163.9° | 209 | 0 | 459 | 0 / 0 |

The surface is unchanged (only contour extraction changed). JP44 gains one closed loop at level 8 m: the
180° spike at `(3204.3,15234.8)` is gone and the pinched figure-eight it belonged to separates into two loops.

## GR4APP12 hidden 30 m (in-band, opt-in QP command of `#216` with `--holdout 30`)

base and fix are identical: `recon_br_n=21792 recon_br_mean=130.635 recon_br_p95=628.749
recon_un_mean=183.635`, `holdout_iso comps=29 turn_deg=20.11`. Matches the `#216` record (130.6 / 628.7).

## Tests

Debug `scripts/hooks/pre-push`: all green. Changed `contour_vertex_on_level_emits_non_degenerate_tie_segment`
to a level vertex whose neighbours straddle the level (the old fixture, a single isolated level peak, now
correctly draws nothing: `contour_isolated_level_peak_draws_no_sliver`). New:
`contour_level_tongue_is_cut_back_to_the_deeper_end` (the JP44 shape),
`contour_level_ridge_with_neighbours_below_draws_nothing`,
`contour_level_ridge_with_neighbour_above_still_contours`. `contour_exact_edge_is_the_level_intersection`
unchanged and green.
