# 236 — Channel axis from depths and isobaths only: axis-first channel detection on real charts

- Stage: 4 product surface (research; landform track)
- Module: GEOMORPH / lab region classifier and tools
- Depends on: #226 (landform classifier brief), #233 (control-only retraction 2026-12-20), #234
- Filed: 2026-12-20
- Complexity: hard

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
