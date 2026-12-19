# 233 — Evaluate the channel classifier against fairway and dredged-area geometry (FAIRWY/DRGARE)

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #226 (classifier research); `tmp/fairway-study/REPORT.md` (2026-12-19 fairway study);
  IHO S-57 / S-101 fairway and dredged-area encodings
- Filed: 2026-12-19 (author request after the fairway chart study)
- Complexity: medium

## Question

Does the chart region classifier's `channel` mask agree with explicit ENC channel evidence — `FAIRWY`
polygons, `DRGARE` dredged areas with maintained depth `DRVAL1`, and `NAVLNE`/`RECTRC` lines — on real
charts where such objects exist? Does it find the dredged trough, does it avoid claiming bed outside a
marked fairway where a fairway is present, and can these chart-authored objects serve as an independent
real-chart channel reference (unlike the aggregate/circular `score_real.py`)?

## What the 2026-12-19 fairway study found (evidence, not orders)

Paths: `tmp/fairway-study/REPORT.md`, `web_notes.md`, `inventory.json`, `results.json`, `summary.txt`,
and the scratch scripts.

- **Online standards.** S-57 has explicit objects: `FAIRWY` (fairway, area), `DRGARE` (dredged area,
  area, `DRVAL1`/`DRVAL2`), `NAVLNE` (navigation line) and `RECTRC` (recommended track) as lines; S-101
  has Fairway surface, FairwaySystem aggregation, DredgedArea surface, RecommendedTrack/NavigationLine
  curves. A fairway is often encoded jointly as a `FAIRWY` polygon + nested `DRGARE` strips with
  maintained depth + `RECTRC`/`NAVLNE` centerlines; it is not necessarily a single polyline. No free
  official St Petersburg / Russian ENC cell was found online, and no RU cell exists in allowed local
  data, so St Petersburg is untestable with current data.
- **Local inventory.** On 21 allowed `data/enc/crossband` cells (blind reserve `AU5HIN01`, `JP34NC8G`,
  `NO5D1311` excluded; row added to `BLIND_ACCESS.md`): 30 `FAIRWY` polygons in 6 charts, 58 `DRGARE`
  polygons in 10 charts, 45 `NAVLNE` + 41 `RECTRC` lines. All `FAIRWY` and `DRGARE` are areas; `DRGARE`
  median length 1.6 km, width 83 m, elongation 13.1; a few are short/wide basin-like. Most `FAIRWY`
  polygons have no `DRVAL1`; their depth sits in nested `DRGARE` and/or is omitted.
- **Soundings are suppressed inside dredged/fairway areas.** For example 0 chart soundings inside all
  `DRGARE`/`FAIRWY` in US5BALAD/AE/AF and 0 inside 20/21 `FAIRWY` in US3EC08M. Sounding-field
  center-vs-flank contrast is therefore near zero (+0.02..+0.59 m; fraction center deeper than both
  flanks 0.11-0.44).
- **Maintained depth gives the signal.** `DRGARE` `DRVAL1` vs flank soundings: median +1.32..+2.25 m
  across 50-400 m offsets, 46-50/58 features positive, median 89-100% stations deeper than both flanks.
  Against flank `DEPARE` `DRVAL1`: +2.60..+4.22 m, 39-41/43 positive, 100% of stations deeper than both
  flanks. Strongest US5BALAD (+8.8 m). `FAIRWY` with nested `DRGARE` (8 features): median +2.0 m, 7/8
  positive. Bare `FAIRWY` without `DRGARE` and `NAVLNE`/`RECTRC` lines show no measurable depth
  contrast. 8/58 `DRGARE` are not deeper than flanks (naturally deep water or conservative `DRVAL1`).
  Controls: 203 random open-water lines give median 0.00 m and fraction 0.00.
- **Study verdict.** Hypothesis supported for explicitly encoded dredged channels (`DRGARE` `DRVAL1`) and
  for `FAIRWY` backed by nested `DRGARE`; not testable for bare `FAIRWY` or `NAVLNE`/`RECTRC` lines alone.

## Why it matters

The closed synthetic battery has truth masks; `score_real.py` is aggregate, partly circular and has no
spatial channel-reference term. `FAIRWY`/`DRGARE` are public chart-authored channel geometry and maintained
depth on real charts, available on a subset of charts. Alignment or disagreement with them would give an
independent real-chart check of channel recall/precision and a possible external audit instrument, or
expose a real-chart failure mode that prevents claiming real-chart channel performance.

## Useful answer

- Identify which allowed charts/features provide a reliable reference: `FAIRWY` polygons with nested
  `DRGARE`, `DRGARE` `DRVAL1` polygons, and where lines are informative. Do not use soundings inside
  `DRGARE`/`FAIRWY` as truth; use polygon geometry, maintained `DRVAL1`, and flank `DEPARE`/soundings.
- Measure on the current research prototype and, if useful, the v11 baseline, per feature/chart:
  overlap of the predicted channel mask with `FAIRWY`/`DRGARE` (area fractions, IoU/precision/recall),
  whether predicted channel crosses outside a marked fairway, center-vs-flank depth using `DRVAL1` and
  flank `DEPARE`, sensitivity to chart scale and feature type, and behaviour on bare `FAIRWY`/lines where
  no depth attribute exists.
- Decide what the evidence may claim: supporting evidence vs independent reference, whether fairway
  geometry should enter the closed battery or stay an external audit, and which charts remain
  uncontaminated blind candidates. Journal any new chart access in
  `tmp/landform-experiment/heldout/BLIND_ACCESS.md` before viewing.
- Any candidate change follows the research loop: written rule before candidate, open/closed separation,
  independent critic, and no tuning to these charts. No product default change from this ticket alone.

## Constraints and traps

- Blind reserve `AU5HIN01`, `JP34NC8G`, `NO5D1311` and `heldout/` stay forbidden unless a journal row
  precedes access. The 21 allowed local crossband cells were already inspected for the separate 2026-12-19
  fairway study, so they are not a future blind reserve for the classifier.
- A `DRGARE` can be a berth, turning basin or canal, not only a fairway; `FAIRWY` without `DRGARE`/
  `DRVAL1` may carry no depth evidence.
- Soundings are suppressed inside dredged/fairway areas; use maintained `DRVAL1` vs flanks and do not
  build a circular depth metric.
- Clean room: public charts and standards only; cite sources; no resampling or smoothing of real chart
  geometry (AGENTS.md).
