# 205 — Corpus-wide §1.1 control sensitivity, the spatial scale of variation, and a blind (no-answer) rule

- Stage: 4 research
- Module: VALIDATE / INTERPOLATE
- Complexity: hard — 60 bench runs over the #196 typed corpus (`crossband_typed_194`), #198+#199 measurer,
  #167 tune and hold-out splits
- Size: one agent-day (spent)
- Depends on: #201, #196, #198, #199 (all closed)
- Blocks: any blind product-default promotion of §1.1 controls (#161)
- Filed: 2026-12-14 (from #201's open question 4)
- Closed: 2026-12-14 — blind critic pass, two calls, verdict `narrowed`, all 8 narrowings applied
- Method: `docs/RESEARCH_LOOP.md` "The iteration"; ledger `backlog/glm/205/LEDGER.md`; gallery notes
  `backlog/glm/205/GALLERY.md`; figure `gates/205/205_sensitivity_and_local_scale.png` (gitignored)

## Goal

1. Corpus-wide one-factor sensitivity of `tensionScale`, `anisoGain`, `contourKinkHinges`, `maxSpacingM`,
   `depthPower` on the #167 **tune** split with the #198+#199 measurer.
2. The chart-derived spatial scale on which `tensionScale` / `maxSpacingM` must depend so one rule serves
   both narrow bends (GR4APP12) and wide shelves (JP44MONC).
3. One blind (no-answer) rule pass on the #167 **hold-out** split. The product default is not flipped.

## Result

**Verdict: the §1.1 tension length is a per-place quantity, not a chart constant.** No chart-derived global
rule is promotable; the default stays.

- **Sensitivity order** (whole-chart direction-1 mean, frozen sample, 5 tune charts, 11 variants each):
  `tensionScale` (up to 24 % on GR4APP12 at ts1, 20 % on JP34NC8G at ts10) ≫ `maxSpacingM` (up to 13 % on
  JP34NC8G at 150 m) ≳ `anisoGain` (≤ 4.4 %) > `contourKinkHinges` (≤ 1.8 %, systematically slightly
  worse on the mean but it removes AU439145's only unexcused break, 53.1° → 0) > `depthPower` (≤ 2.3 %
  mean; a smoothness lever: JP34NC8G's worst unexcused break 103.4° → 85.8° from power 0.8 to 1.5).
- **The #201 "one `ts` cannot serve both sites" result does not scale to charts.** At a frozen
  representative crop per chart, the PASS/FAIL verdict is unchanged over `ts ∈ {1, 2.5, 5, 10}` for 4 of 5
  charts: GR4APP12 and GR3CFQQK pass at every ts, US3EC08M fails `wiggleRatio` at every ts, JP34NC8G fails
  the same five reasons at every ts, AU439145 fails `maxStickTurn` at every ts (only its reason list grows).
  The narrow window is a property of the two #201 site crops.
- **The governing scale is the local bracket-strip width `w(x)`**, the distance from the isobath being
  built to its two bracketing source contours. It spans ~30 m to > 15 km inside one chart (GR4APP12's worst
  sample at 5224 m against a bracketed p50 of 1349 m; JP34NC8G's at 15 413 m against 3124 m). Base vs
  `ts = 10`, sample by sample: the absolute *and* relative effect of the same tension change rises with
  local width (GR4APP12 0.02 → 0.27 of the sample's own deviation; JP34NC8G 0.01 → 0.26), and 75–92 % of
  the total change sits in samples wider than the chart's own p50. Chart constants do not order the
  response: the largest mean gain (JP34NC8G) and the largest worst-case damage (GR4APP12, `d0` max
  799 → 1208 m) sit on adjacent `medianEdge` values (121.5 vs 83.0 m), while the chart with the largest
  `medianEdge` (US3EC08M, 317 m) is the least sensitive.
- **The two #201 sites are one local variable at values their charts do not separate.** Local bracket width
  at the site (rows within 4 km of the crop centre) and the length each site demands:
  GR4APP12 100 m bend — width 2135 m, passing `L_t` 207.5 m → ratio 0.097 (52.4° / **0°** / 157.2° / 89.0°
  at ts 1/2.5/5/10); JP44MONC 10 m shelf — width 10 531 m, best `L_t` 841 m → ratio 0.080, and the site
  never passes (115.9° / 133.1° / 102.4° at ts 2.5/5/10; best seen 54.9° with `--tension-max-spacing 100`,
  ratio 0.044). The ratios that work sit in one band while the *chart-average* widths differ by only 1.8×,
  so a chart-keyed rule cannot place `L_t`. A constant `L_t/w ≈ 0.08` is consistent with the site data but
  **not established** (JP44's shelf never passes), so it is a hypothesis for #213, not a result.
- **Blind pass (12 hold-out pairs = 7 surfaces; 2 charts never used for tuning).** Rule R3
  (`ts = clamp(0.4 · soundingNN / medianEdge, 2, 8)`, no cap change) was the only candidate that changed no
  PASS/FAIL verdict on the tune split. On the hold-out split it clears both new charts' unexcused breaks
  (NO3B1208 4 → 0; JP44MONC 19 → 3, worst 165.7° → 98.2°) at −4.4 % / +0.8 % mean — and worsens the worst
  unexcused break on two already-tuned charts (JP34NC8G 107.0° → 175.0°; AU439145 53.1° → 74.7°, spikes
  1 → 3). Under "zero visibly inadequate places" that is a regression: **no rule promoted, default
  unchanged (#161)**. Rules R1/R2 (chart-keyed `maxSpacingM = w/6`) broke GR3CFQQK's crop on the tune side
  (PASS → 73°), so they never reached the blind pass.

Promoted follow-up: **#213** — per-vertex tension length `L_t(x) = clamp(c · w(x), …)`.

## How it works

`backlog/glm/205/scripts/`:
- `sweep.sh <pairs-file> <TAG> [flags]` — one `crossband_bench` run per pair: holdout solve,
  `--holdout-records` (frozen per-sample table), `--holdout-plot` at the pair's frozen crop centre
  (`centers.txt`), `LL_DIAG=1`, `--tension-pcg 2500`.
- `apply_rules.sh <pairs-file> <R1|R2|R3>` — the same run with the rule's flags looked up per chart.
- `features.py` — per chart: mesh `medianEdge`/`L_t` from a base solve, strip-width p50/p90 and cap-bind
  share from the records, sounding nearest-neighbour spacing from the chart, and the frozen crop centre
  (median-width sample closest to the rung centroid — answer-free). Writes `centers.txt`, `features.tsv`.
- `rules.py` — the three rule candidates as CLI flags; `summ.py` — one row per (tag, pair): whole-chart
  direction-1/0 statistics, the crop's #198/#199 metrics, solver diagnostics; `table.py` — markdown;
  `worst_sites.py` — the per-local-width-bin response; `plot_205.py` — the figure.

## Diagnostics

- Per run: `DIAG tension L_t=<m> medianEdgeM=<m> scale=<ts>` (added 2026-12-14, `LL_DIAG`-guarded) —
  proves `L_t = ts × medianEdge` is one global scalar per solve; `DIAG pcg rN/b` gives the true residual of
  the holdout solve; `DIAG final audit` gives the non-P1 share.
- Crop smoothness: `iso_quality --chart <cell> --holdout <L> <plot>` prints `maxTurn10`, `spikes50`,
  `unexc50`, `maxUnexc10`, the gate, and the REF row for the same crop.
- Population check: `ref_sample_n` / `ref_sample_hash` in the `.plot` META are identical for every variant
  of a pair; direction-0 row counts differ per variant and are diagnostic only.
- Replay: `bash backlog/glm/205/scripts/sweep.sh backlog/glm/205/scripts/pairs_tune.txt base` then
  `python3 backlog/glm/205/scripts/summ.py data-local/205/base`.

## What connects where

- Measurer: `src/validate/iso_quality.*`, `IsoBreakField`/`IsoStrip` (#198/#199), `tools/iso_quality.cpp`.
- Benches: `tools/crossband_bench.cpp`; surface: `src/interpolate/tension_surface.cpp`
  (`L_t = tensionScale · medianEdgeM`, `maxSpacingM`, `maxFreeNodes`).
- Feeds #213 (per-vertex tension length). Neighbour filed independently the same day: **#212** (tension
  overshoots where the chart determines the slope) — its evidence is the same worst-case column this ticket
  quotes (`d0` max 799 → 1208 m on GR4APP12 between ts 2.5 and 10); the two tickets should be read together. Side findings filed here point at #203/#204 (structural gate
  failures are mesh/face artifacts, not control settings) and at `tools/iso_quality.cpp` (header/row format
  mismatch on empty samples).

## Not done here

- No product-default change (#161).
- `maxSpacingM` could not be swept as a single factor at the default node budget (`maxFreeNodes = 40000`
  already 78–95 % consumed on four of five tune charts), so the `ms` rows measure the cap after saturation.
- One crop per chart for smoothness; the #201 site crops were run separately for exactly that reason.
