# 236 — Channel axis from depths and isobaths only: axis-first channel detection on real charts

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #226 (landform classifier brief), #233 (control-only retraction 2026-12-20), #234
- Filed: 2026-12-20
- Complexity: hard
- Start date: 2026-12-20 (multi-role research session 236-1; orchestrator `thr_yvcym79rua`)
- Completed: 2026-12-20 (critic ACCEPT_PARTIAL; not promoted)

## Context and reason

Author rule (2026-12-20): DRGARE and FAIRWY objects are evaluation/control truth only. Channel
detection must use depths and isobaths only. The rA2–rA6 / v13 / v14 prototype was retracted because
`exact_depare_channel` read chart DEPARE `zmin == zmax` records (DRGARE polygons from
`tools/enc_to_chart.py`) as channel candidates and copied accepted polygons into the channel mask.
See `DECISIONS.md` 2026-12-20 retraction and the correction in
`backlog/new/233_channel_classifier_against_fairways_drgare.md`; `tools/run_battery.py` default is
restored to v12 (`tmp/landform-experiment/F17/rA14/prototype.py`). The old base TIN detector also
leaves unsupported blobs outside targets (example: 9,281 extra cells on AU439145).

The first terrain-only experiment is in `tmp/landform-experiment/F19/` (scratch, not committed):
`terrain_train_chart1.py`, `eval_chart1_v0.py`, `chart1_v0_result.json`, `chart1_v0_zoom.png`,
`chart1_v0_profiles.png`. It trains a per-cell logistic model on `regions_bench` terrain/isobath
features plus Gaussian/Hessian transforms of depth `z_p1`, and uses AU439145 DRGARE masks only as
truth. On AU439145: precision 0.61, recall 0.70, IoU 0.48 (DRGARE 2281 10,958/15,497 cells;
small 692/693/1606 missed); the old base terrain detector on the same chart gives 0.13/0.08/0.05.

Two open problems from that experiment:
1. The v0 output is only per-cell probabilities / a smoothed cell mask. It has no channel axis,
   width, or cross-section continuity; isobath skeleton features are inputs, not an output axis.
2. Cross-channel profiles (`chart1_v0_profiles.png`) show that the break in the middle
   (y ≈ 65.5–69.1 km) often coincides with a narrow strip lying on a slope/terrace with little or no
   local centre-vs-flank trough (e.g. y = 67.4 km: 14.6 m inside vs 15.0 m left / 13.8 m right), while
   lateral extensions can lie over deeper or ambiguous terrain (e.g. y = 74.2 km). Deviation from
   the DRGARE outline alone is not a verdict on whether a cell belongs to a channel.

Author requirement: a channel must always have an axis (centreline). Output that is only cells
without an axis is not a channel representation.

## Question

Using only chart depths and isobaths (soundings, TIN P1 depth, depth contours), how should a
channel axis and corridor width be defined, detected and verified on real ENC charts? Start from
AU439145 (the first tune chart; evidence in `tmp/landform-experiment/F19/`) and the allowed
tune/dev charts. What cross-sectional/profile evidence establishes an axis along which depth
supports a channel, where does the data not support an axis, and how does an axis-based result
compare with DRGARE/FAIRWY control masks without fitting to their outlines?

The researcher owns the method choice. Methods, thresholds and representations are open.

## Useful answer

- A clear definition of channel axis and width, and a prototype/experiment that emits an axis with
  width/cross-section evidence (cells only around the axis), or a measured conclusion that no stable
  terrain-only axis is supported at a stated scale.
- Per-axis / per-section measurements against DRGARE/FAIRWY control masks and depth-isobath
  profiles, separating missing data or absent depth contrast from method failure, and showing
  whether gaps or lateral extensions are evidence-supported.
- Controls for the axis/width machinery: synthetic channels, bends/branches, broad basin/no-channel
  cases, rotation/dx/scale checks; open-regression status and explicit transfer limits.
- A recommendation whether the result should replace v12 as the research prototype; no promotion
  or product-default change from this ticket alone.

## Constraints

- DRGARE and FAIRWY are control/evaluation truth only: never use their geometry, maintained-depth
  records or exact-depth chart records as detector input, candidate, feature or output control
  (including chart DEPARE entries with `zmin == zmax`).
- Channels are determined from depths and isobaths only. Keep chart/TIN vertices and depths exact;
  clean room and public charts/standards only (see `AGENTS.md`).
- Allowed local crossband cells are tune/dev data; blind reserve `AU5HIN01`, `JP34NC8G`,
  `NO5D1311` is spent and `heldout/` stays blocked unless a journal row precedes access. The
  do-not-label split from #233 is not a channel target.
- Follow the research loop: written rule before candidate, open/closed separation, independent
  critic. Preserve the F17 closed rule unless a dated decision revises it; product default
  `tension` and `src/` remain unchanged.
- v12 remains the research prototype until a candidate passes the required evidence and critic.


## Session 236-1 result (2026-12-20, multi-role research)

Mode: orchestrator (`thr_yvcym79rua`) + open-scratch executor rA (`thr_qfns5m3a2g`,
`opencode-go/deepseek-v4.1-flash`) + independent critic (`thr_c89uh87526`,
`qwen3.8-flash`). All `F20/` and `S236/` paths below are under `tmp/landform-experiment/`. Rule/targets were written before the candidate in
`backlog/glm/236/LEDGER.md`; the executor worked only in the open scratch
`tmp/landform-experiment/F20` (sanitized charts, `d_wall`/`d_land` removed by the scorer
interface), the orchestrator held independent/closed synthetic controls in
`tmp/landform-experiment/S236/`.

**Answer.** A depth-only axis-first representation is possible on synthetic channels and part of
AU439145, but at this scale it does not separate maintained DRGARE/FAIRWY channels from natural
channels/extensions, and no stable terrain-only axis is supported over the whole AU439145 control.
The prototype `F20/axis_prototype.py` (final sha256
`a44dbe90c45d93cd27d87d71b1a54ae9bc2027ab11e39bbcb721faf2cec82128`;
`S236/candidate_rA/axis_prototype_final.py`; method/version log `F20/RESULTS.md`) uses only raw
`z_p1` and grid geometry: scale-space Gaussian-Hessian depth-ridge response + NMS, graph-diameter
ordered axes, half-depth flank-crossing width (growth capped 1.15× scale width), bank-crossing
recentre, raw-depth per-section evidence (`margin_m = center_z - max(left_z, right_z)`; status
`supported`/`weak`/`absent`/`insufficient`), depth-range and longitudinal-hump gates, and
rectangular cells only around supported runs (boundary-clipped; zero axisless components).

**Measured on open controls/data (orchestrator reproduced every number with `S236/axis_score.py`).**
- AU439145 (tune union 15,706): 10 axes, 17,646 cells, intersection 5,157; **P 0.29, R 0.33,
  IoU 0.18** (written 0.35/0.35/0.20 missed; precision hard floor 0.25 met); 2281 5,142/15,497
  (0.33), 1606 15/71, 692/693 0; no-label DRGARE 599/4,481; runtime 15 s. Independent section
  profile: 83.2% of emitted axis length inside the control supported at the emitted width
  (5,534/6,648 m; median margin +2.54 m); supported outside 11,244 m vs unsupported outside
  6,518 m (gaps/extensions reported per axis); chord centre offset median 125 m, width ratio
  median 1.05 (p10 0.61, p90 2.50); 0 validation errors, 0 stray cells, 0 axisless components.
  Orchestrator control-centerline diagnostic (raw `z_p1`): only 0.40 of DRGARE 2281 centreline is
  depth-supported at its own width (y 60-65 km 0.82; middle y 65.5-69.1 km 0.13, 8/181 rows any
  support; y 70-75 km 0.28); small 692/693/1606 0.00/0.00/0.05.
- All 11 allowed tune charts: nCh 62,620, intersection 14,936, **P 0.24 / R 0.32 / IoU 0.16**;
  corrected corridor split 35,590 cells **P 0.24 / R 0.42 / IoU 0.18**; no-label DRGARE predicted
  2,005/9,953 (target <=827 missed; 1,101 au5has01 + 599 AU + 305 us5balae); stray/axisless/
  over-unsupported 0 on every chart; only AU439145, NO3B1208 (0.55/0.42), US5BALAD (0.68/0.94) and
  US5BALAE (0.14/0.51) carry overlap, seven charts zero/near zero.
- Open synthetic controls (`F20/axis_controls_open`): straight/rot30/bend/branch/dx20-wide channels
  all pass (axis coverage 0.97-1.00, mean centre distance 0.9-7.9 m, width ratio 0.93-1.01, mask
  IoU 0.77-0.94); basin/flat 0 axes, 0 cells; stray/axisless 0.
- Closed synthetic controls (`S236/closed_controls`, unseen by executor): first pass caught a real
  transfer failure — a closed smooth basin emitted 1 false axis/2,747 cells while channel bend/
  branch/rot45-dx15 and flat passed. The executor reproduced broad/elliptical basin false axes on
  open constructed controls and added the longitudinal-hump gate; recheck on the frozen closed set
  passes all 5 controls (basin/flat 0/0; channels bend IoU 0.80, branch 0.78, rot45 0.80).
- Integrity/open regression: candidate source imports only stdlib+numpy, no file/control-mask/
  geometry reads, no scene/rcid/chart literals; tune input manifest/TSVs/control masks unchanged;
  v12 (`F17/rA14/prototype.py` sha `ac56c08a...`), `tools/run_battery.py` and `src/` untouched; F17
  closed rule preserved. Scorer mutation set on closed controls catches shifted axis, quarter-width,
  stray/axisless blob and basin false axis; failures 0 (`S236/test_axis_score.log`).

**Critic and limits.** Independent critic report `S236/critic_reports/CRITIC_REPORT_rA.md`:
**ACCEPT_PARTIAL**, no leakage, all open numbers reproduced. It found: the support metric is
width-relative/scorer-consistent (margin correlation 0.998; fixed ±60-100 m flank support on AU
only 0.07; 6/10 AU axes saturate at the 556.6 m width cap), so high support is not independent
evidence of a dredged channel; a closed flat-bottomed pit (`rx 800/ry 250 m`) emits 1 axis/1,010
cells and a chain of four round pits emits 1 axis/1,481 cells (v7 hump gate does not catch these);
a 60 m all-NaN strip across a channel is crossed silently; axis offset vs control is 125 m on wide
asymmetric sections; small/shallow cuts and wide corridors are outside the scale/gate range;
au5has01 nuisance ridges drive the no-label miss. These are recorded as limits and next checks
(scorer fixed-offset support; closedness/rim gate; pit-chain split; minimum finite samples and
contiguity; censored-width reporting; add failing synthetics to the battery).

**Recommendation.** Do **not** replace v12 from this ticket. v12 remains the research prototype
(`tools/run_battery.py` default), no promotion or product-default change; the axis-first prototype
stays a research candidate in `F20` with the limits above. Replay (from `tmp/landform-experiment`): `python3 F20/axis_eval.py --classifier
F20/axis_prototype.py --mode tune --keys au439145` and `--mode controls`, or `python3
S236/axis_score.py --classifier S236/candidate_rA/axis_prototype_final.py --mode tune` and
`--mode controls --controls S236/closed_controls`.
