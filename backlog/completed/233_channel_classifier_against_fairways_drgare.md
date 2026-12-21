# 233 — Tune the channel classifier on fairway/DRGARE charts where the depth step is real

> **Closed 2026-12-21: v13/v14 DRGARE-candidate route retracted 2026-12-20 (`88c06f3`; DRGARE/FAIRWY are control truth only); terrain-only channel detection continued in #236/#237 and shipped in #238.**

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #226 (classifier research); `tmp/fairway-study/REPORT.md` (2026-12-19 fairway study);
  IHO S-57 / S-101 fairway and dredged-area encodings
- Filed: 2026-12-19 (author request after the fairway chart study)
- Revised: 2026-12-20 (author: if the depth change coincides with the fairway/DRGARE object, retune
  the classifier on those data)
- Complexity: medium

## Question

On real charts, where a `FAIRWY` or `DRGARE` object coincides with a measured depth step (the
encoded channel/dredged bed is deeper than its flanks), use those objects and that depth evidence
to retune the research channel classifier so that it finds the same corridors. Where the object
has no depth step, do not treat it as a channel label.

## What the 2026-12-19 fairway study found (evidence, not orders)

Paths: `tmp/fairway-study/REPORT.md`, `web_notes.md`, `inventory.json`, `results.json`, `summary.txt`,
and the scratch scripts.

- **Online standards.** S-57 has explicit objects: `FAIRWY` (fairway, area), `DRGARE` (dredged area,
  area, `DRVAL1`/`DRVAL2`), `NAVLNE` (navigation line) and `RECTRC` (recommended track) as lines; S-101
  has Fairway surface, FairwaySystem aggregation, DredgedArea surface, RecommendedTrack/NavigationLine
  curves. A fairway is often encoded jointly as a `FAIRWY` polygon + nested `DRGARE` strips with
  maintained depth + `RECTRC`/`NAVLNE` centerlines; it is not necessarily a single polyline. No free
  official St Petersburg / Russian ENC cell was found online at the time of the study. On
  2026-12-19 three St Petersburg cells were added to `data/enc/crossband` from the local `winhome`
  chart store (`H:\Serg\Trs\ENC_ROOT`): `8T62BD06`, `RU5NTL01`, `8T62B201` (journal:
  `tmp/landform-experiment/heldout/BLIND_ACCESS.md`; addendum in `tmp/fairway-study/REPORT.md`).
  `RU5NTL01` carries 2 `FAIRWY` polygons and shows FAIRWY-only centre-vs-flank contrast of
  +1.8..+3.1 m on `Korabel'nyy Channel`; the three cells carry no `DRGARE`. St Petersburg is now
  testable for FAIRWY geometry, not yet for DRGARE.
- **Local inventory.** On 24 allowed `data/enc/crossband` cells (blind reserve `AU5HIN01`, `JP34NC8G`,
  `NO5D1311` excluded; row added to `BLIND_ACCESS.md`): 32 `FAIRWY` polygons in 7 charts, 58 `DRGARE`
  polygons in 10 charts, 68 `NAVLNE` + 94 `RECTRC` lines. All `FAIRWY` and `DRGARE` are areas; `DRGARE`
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
- **First RU/St Petersburg classifier check (2026-12-19).** On `RU5NTL01` (dx=30 m), the rA14 channel
  mask against `FAIRWY` polygons gives precision 0.07, recall 0.12, IoU 0.05. Control `US5BALAD`
  (dx=25 m) gives precision 0.46, recall 1.00, IoU 0.46. The classifier does not find the St Petersburg
  fairway. Scratch script: `tmp/landform-experiment/heldout/real_spb/score_ru5ntl01.py`.

## Why it matters

The closed synthetic battery has truth masks; real-chart channel recall still has no chart-authored
training target. The 2026-12-19 study already showed that the depth step is real on a subset of
objects: `DRGARE` `DRVAL1` vs flanks, `FAIRWY` backed by nested `DRGARE`, and on `RU5NTL01` the
bare `FAIRWY` of `Korabel'nyy Channel`. v12 currently misses that St Petersburg fairway
(precision 0.07, recall 0.12, IoU 0.05). The author's instruction is to use the coinciding cases
as tuning data for the classifier, not only as a pass/fail audit.

## Useful answer

- Split the inventory into two sets, per feature: **tune** where the depth step coincides with the
  object; **do not label** where it does not (`DRGARE` not deeper than flanks, bare `FAIRWY` or
  `NAVLNE`/`RECTRC` with no depth contrast, berth/basin `DRGARE`). Record the split before any
  classifier change.
- On the tune set, measure v12 (and v11 as rollback) overlap with the polygons, then retune the
  channel detector so those corridors are found. Soundings inside `DRGARE`/`FAIRWY` are suppressed;
  the depth evidence is maintained `DRVAL1` / flank `DEPARE` and soundings, plus the measured
  centre-vs-flank step where soundings exist (as on `RU5NTL01`).
- After retuning, report overlap on the same tune set and whether the F17 closed synthetic rule
  and pit/bank floors still hold. Charts used for tuning are spent as a later blind reserve.
- Any candidate change follows the research loop: written rule before candidate, open/closed
  separation, independent critic. No product default change from this ticket alone.

## Constraints and traps

- Blind reserve `AU5HIN01`, `JP34NC8G`, `NO5D1311` and `heldout/` stay forbidden unless a journal row
  precedes access. The allowed local crossband cells, including the three St Petersburg cells, are
  tune/dev data for this ticket after the 2026-12-19/20 inspections; they are not a future blind
  reserve for the classifier.
- A `DRGARE` can be a berth, turning basin or canal, not only a fairway; `FAIRWY` without a measured
  depth step is not a channel label.
- Soundings are suppressed inside dredged/fairway areas; use maintained `DRVAL1` vs flanks and do not
  build a circular depth metric. Tune only on features where that depth step is already measured.
- Clean room: public charts and standards only; cite sources; no resampling or smoothing of real chart
  geometry (AGENTS.md).

## Session 226-3 result (2026-12-20)

Written split (`tmp/landform-experiment/S226/session3/tune_split.json`, re-measured from source,
matches the 2026-12-19 study to 0.000 m): 90 area features on the 24 allowed cells -> **39 tune
(36 DRGARE + 3 FAIRWY), 51 do-not-label**. Nine exported tune charts cover 34 features; AU439145
(4 DRGARE) and NO3B1208 (1 FAIRWY) were not exported (`regions_bench` did not finish in 21 min on
AU439145's 240k contour segments).

Baseline v12 on the 9 charts: pooled recall 0.21, precision 0.38, IoU 0.15; `us5balad` 1.00/0.46,
`ru5ntl01` 0.11/0.07 (`Korabel'nyy` 1698 0.00), six charts zero.

Candidate rA2 (`tmp/landform-experiment/F18/rA/prototype.py`, sha256 `b1d2241c...`) is a clean
partial candidate, **not promoted**:
- exact-depth chart DEPARE (DRGARE `zmin == zmax`) accepted only with elongation >=2, non-degenerate
  ring spread (>1% `z_rng`), scale-relative flank step (>2% `z_rng` and >25% spread), 8-sector
  both-flank test, skeleton proximity <=2.8*max(s_snd,2dx);
- local sparse-chart corridor (`wet & df_ch>0 & p1_chord_dev<1 & parallel_deg>45`, connected,
  `corridor_ok` and `flank_score>=0.5`) when no exact DEPARE accepted on a `real_enc` chart.
- Tune: pooled recall **0.40** (7,719/19,079; target 0.60 not met), precision 0.53, IoU 0.35;
  median feature recall ~1.0; 31/34 features nonzero; no-label DRGARE 200 cells unchanged
  (au5has01 394/395 baseline only). `ru5ntl01` 1698 recall 0.56 / precision 0.23 (v12 0.00/0.07),
  1697 0.74. `au5cpt01 139` and `jp54monc 220` rejected (step ratios 0.07/0.15 vs no-label
  reject zone 0.16-0.17); `jp54monc` zero overlap.
- Open regression: `score_real.py` diff vs rA14 only `au5` channel 1,240 -> 1,291 tune cells (PASS);
  `jp54` EMPTY-OK 0, `gr5` 43 INSUFFICIENT, `gr5v6` 78 PASS, `balad` 8,496 PASS; bank/pit/wall
  identical; synthetic 38/44 byte-identical; controls 40 PASS; mutation set 11/11. Closed F17 rule
  `S233_rA2` PASS, battery rows identical to `F17_rA14`.
- Critic rA2 ACCEPT_PARTIAL (`F18/critic_r2/CRITIC_REPORT_rA2.md`): no leakage; limits: no interior
  TIN anomaly check on exact-DEPARE adoption (fabricated exact DEPARE on silent terrain accepted),
  gated-copy recalls on 4 charts are not discovery, corridor rule n=1 positive, P-ch3 union after
  repair, `real_enc` threshold near jp54 export coverage.

v12 remains the research prototype (`F17/rA14/prototype.py`); product default `tension` and `src/`
unchanged. Next checks: sounding-station flank evidence for `au5cpt01 139` and `jp54monc 220`; an
interior-anomaly term and a fresh closed reserve before any exact-DEPARE adoption; corridor-rule
transfer on a second sparse chart.

## Follow-up rA3/rA4 (2026-12-20)

- **Split correction before rA3:** AU5CPT01 DRGARE 139 is a wide irregular dredged area/basin
  (1.06-1.08 km^2; raster PCA aspect 1.83; `corridor_ok` False, width profile 2.06/0.55), so it is
  do-not-label under the berth/basin clause (`SPLIT_CORRECTION_139.md`). Corrected split: 38 tune
  globally; 33 tune features / 8,441 cells on the 9 exported charts. Original split remains
  reported unchanged.
- **rA3/rA4 candidate** (`F18/rA/prototype.py` = `prototype_233_rA4_final.py`, sha256
  `569c5357...`): adds `_sounding_flank_route` — for corridor-shaped exact-depth DEPARE polygons,
  chart soundings at perpendicular flank stations of the medial-axis spine, offset 3.75*half-width,
  R=max(2*half-width,dx), IDW k=4; >=5 pairs, non-degenerate spread >1% `z_rng`, frac center deeper
  than BOTH flanks >=0.5, median gap >1% `z_rng` and >20% spread. rA4 filters non-finite sounding
  depths (NaN fake control 0), fixes docstring/dead `s_snd`, adds offset/R/dx sensitivity and no
  retuning.
- **Tune result rA4:** original split recall 0.43 / precision 0.55 / IoU 0.32 (no-label DRGARE 200);
  corrected corridor split recall 0.97 / precision 0.55 / IoU 0.54, median feature recall 1.00,
  every chart nonzero; `jp54monc` 220 490/490 via sounding route; `us5balad` 1.00; `ru5ntl01`
  1698 0.56/0.23, 1697 0.74. Route census: gated-copy 3,984 / baseline-path 3,918 / discovered 307.
- **Validation:** synthetic 38/44 byte-identical; controls 40 PASS; `score_real.py` diff vs rA14
  only au5 channel 1,240 -> 1,291 (PASS); mutation set 11/11; closed F17 rule `S233_rA4` PASS,
  rows identical to `F17_rA14`. Critic rA3 ACCEPT_PARTIAL: no leakage, exact reproduction, **do not
  replace v12**.
- **Extended chart:** NO3B1208 exported (FAIRWY 345, 11,443 cells at dx 60): rA4 388 cells / 379
  overlap (precision 0.977, recall 0.033, same as v12/rA2); including it would lower corrected
  pooled recall to ~0.43. AU439145 export did not finish (>40 min).
- **Limits:** exact-DEPARE adoption is record-vs-flank corroboration without interior TIN anomaly
  check (fabricated record on silent terrain accepted); corrected PASS is 9-chart manifest-scoped;
  `corridor_ok` gates both label eligibility and acceptance (partly definitional); sounding route
  has n=1 positive with offset window 3.0-4.5 half-widths (3.75 mid-window), rejects R<1.0*hw and
  dx=60 (half-width quantizes to 120 m, gap/spread fails); P-ch3 union after `channel_repair`;
  ring=2dx; `real_enc` threshold window-dependent.

rA4 remains not promoted (v12 = `F17/rA14/prototype.py`; product default `tension`; no `src/`
change). Next: interior/depth-attribute validation or polygon-derived half-width robust to dx=60
plus a fresh closed reserve; second positive sparse chart for the local corridor rule; full
11-chart split if AU439145 is ever exported.

## rA5 result and promotion (2026-12-20)

rA5 (`F18/rA/prototype.py` = `prototype_233_rA5_final.py`, sha256 `6986f20c...`) is promoted
to working research prototype **v13** (`tools/run_battery.py` default; copy
`S226/production_v13_rA5.prototype.py`); v12 remains rollback; product default `tension` and
`src/` unchanged.

- **Local corridor transfer to NO3B1208:** generic route on coarse sparse charts
  (`s_snd>=10*dx`, `real_enc`, `not dep_ch.any()`): components of `wet & df_ch>=1`, size >=1%
  grid, `corridor_ok`, `flank_score>=0.85`. Keeps 28,923-cell component (truth 10,699/11,443,
  recall 0.935, precision 0.370), rejects 4,740-cell sibling (flank 0.82); existing ru5ntl01
  trace route unchanged; all 5 open non-tune charts keep 0 new cells.
- **Grid-invariant sounding scale:** `_vector_half_width(segs)` from chart DEPARE vector geometry
  replaces raster half-width in sounding flank route; JP54MONC 220 (vec_hw 96.3 m) accepted at
  dx 20/40/60 (nSt 50/50/28, frac .96/.96/1.00, gap/z .022), no-label JP44 features reject at
  all three dx, fake controls incl NaN PASS.
- **Tune 10-chart:** CORRECTED corridor split recall 0.95, precision 0.43, IoU 0.42, median
  feature recall 1.00; original 10-chart 0.62/0.43/0.34; original 9-chart tables unchanged
  (0.43/0.55/0.32; corrected 0.97/0.55/0.54); no-label DRGARE 200 (139 zero). Discovery census
  (18,908 corrected intersection): gated-copy 3,984 / baseline-path 3,918 / TIN-ring 307 /
  generic-envelope 10,699 at precision 0.37.
- **Validation:** synth 38/44 byte-identical to rA14; controls 40 PASS; `score_real` diff only
  au5 1,240 -> 1,291 tune cells; mutation 11/11; closed F17 `S233_rA5` PASS rows equal `F17_rA14`;
  critic rA5 ACCEPT_PARTIAL reproduces all numbers, no leakage, recommends replacing v12 as
  working prototype.
- **Limits recorded in RESULTS/ledger:** generic route is chart-family-shaped — us5balae
  28,795-cell blob (corridor_ok, flank 0.880, s_snd/dx 13.8) blocked only by `not dep_ch.any()`
  (counterfactual extra ~26.4k cells drops 10-chart corrected precision to ~0.27-0.29); au5has01
  9,669-cell blob (flank 0.928) blocked only by `s_snd>=10dx`; flank 0.85 margin +0.06/-0.03;
  generic envelope untrimmed (P-ch3), `df_ch>=1.0 m` absolute floor, generic dx untested beyond
  60; sounding route n=1 positive with 3.75*vec near upper edge of 2.5-4.0 window; exact-DEPARE
  adoption remains record-vs-flank corroboration with no interior TIN anomaly check; manifest/
  tune_eval path resolution fixed to scratch-relative; no new blind reserve.
- **Next checks:** trim/repair generic envelope and remove chart-family couplings; test generic
  route dx and held-out sparse charts; interior/depth-attribute validation for fabricated records;
  full 11-chart split if AU439145 export ever completes.

## rA6 result and promotion (2026-12-20, full 11-chart tune set)

All 11 exported tune charts measured (including AU439145 and NO3B1208).

- **Fast wall distance:** `_fast_dist_to_segments(R=6*h)` + cropped exact EDT + 24+24 wet-sample
  validation of precomputed `d_wall`; raw TSV d_wall mismatches chart walls by 3.2e2-5.4e3 m on
  16 real charts and is rejected; full-grid equivalence maxDiff 0 on 6 charts; AU439145 classify
  640 s -> 17 s, 11-chart tune_eval 44 s.
- **Decoupling:** local routes no longer gated by `not dep_ch.any()`; trace (`s_snd<10dx`, size
  >=max(30,0.001*ncell), corridor, flank>=.5) and generic (`s_snd>=10dx`, size 0.01..0.30*ncell,
  corridor, flank>=.85). Kept only ru5ntl01 485 and no3b1208 28,923; us5balae 28,795 blob
  rejected size_out; au5has01 9,669 rejected trace regime; open charts kept 0.
- **AU439145 DRGARE 2281:** sounding route with vector aspect >=15 alternate shape gate and
  removal of global gap>0.2*spread clause recovers 15,497/15,497 (recall 1.00; nSt46 frac .65
  gap/z .083 spread/z .701); no-label 2088/2285/2610 reject; no-label DRGARE total 827 baseline
  (627 AU439145 + 200 au5has01; 139 zero).
- **Tune 11-chart:** CORRECTED recall 0.97, precision 0.50, IoU 0.49 (original 11 .75/.50/.43);
  10-chart and 9-chart tables unchanged; NO3B1208 .93/.37; ru5ntl 1698 .56/.23; jp54monc 220
  490/490; us5balad 1.00.
- **Validation:** synth 38/44 byte-identical, controls 40 PASS, `score_real` diff vs rA14 only
  au5 1,240 -> 1,291; mutation 11/11; closed F17 `S233_rA6` PASS rows equal `F17_rA14`; critic
  rA6 ACCEPT_PARTIAL reproduces all numbers, no leakage, recommends replacing v13.
- **R6 limits (recorded in `F18/rA/RESULTS.md`):** 0.30 size cap window-bound (us5balae false
  blob admitted at +6% window, no3b positive lost at -13% area); gap>0.2*spread removal
  load-bearing for 2281 and admits synthetic bimodal noisy corridor; aspect>=15 not a wide-shape
  guard (us5balae no-label 84/88/91/92 aspects 29-50 pass shape, reject few_stations/frac);
  `_precomputed_dw_ok` samples 24+24 wet cells only (dry garbage latent, masks wet-gated);
  au5has01 blob rejected by regime not cap; carried limits (record adoption, P-ch3, ring=2dx,
  flank .85 single-chart margin, df_ch>=1 m, sounding n=1/3.75 window, manifest scope).

rA6 (`F18/rA/prototype.py` = `prototype_233_rA6_final.py`, sha256 `ec6764e7...`) is promoted to
working research prototype **v14** (`S226/production_v14_rA6.prototype.py`; `tools/run_battery.py`
default path already resolves `F18/rA/prototype.py`); v13 (rA5) and v12 remain rollback; product
default `tension` and `src/` unchanged. Next checks: terrain separator replacing window-bound 0.30
cap; trim/repair envelopes (P-ch3); spread-ratio guard keeping 2281 without synthetic noisy
admits; interior/depth-attribute validation; dx transfer on sparse charts; new blind reserve.


## Correction (2026-12-20): DRGARE/FAIRWY are control only; v14 retracted

Author rule: DRGARE/FAIRWY are evaluation/control truth only; channel detection must use
depths and isobaths only. `exact_depare_channel` in rA2–rA6 read chart DEPARE records
with `zmin==zmax` (DRGARE polygons from `enc_to_chart.py`) as candidates and copied the
accepted polygon into channel output, so the 0.97 recall / 0.49 IoU result is invalid.
The route is removed; `tools/run_battery.py` default restored to v12
(`F17/rA14/prototype.py`); v13/v14 promotion withdrawn. Terrain-only rerun after
disabling the route: CORRECTED precision 0.32 / recall 0.46 / IoU 0.23; 8 of 11 charts
zero/near zero; only US5BALAD (1.00/0.46), NO3B1208 (0.93/0.37), RU5NTL01 (0.59/0.23).
The old base detector's unsupported blobs outside targets (9,281 cells on AU439145) are
also visible and must not be counted. Rebuild channel detection strictly from depths and
isobaths; product default `tension` and `src/` unchanged.
