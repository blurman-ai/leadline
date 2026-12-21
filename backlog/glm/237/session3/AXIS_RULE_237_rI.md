# AXIS_RULE_237 addendum for session 237-3 round rI (orchestrator, before any rI candidate)

`AXIS_RULE_237.md` and addenda `_rC` … `_rH` stay in force. Starting point: the best rH run
(`axis_prototype.py`, sha `d90b5064...`, section "#237 executor rH — sounding-only channels…" of
`RESULTS.md`). The other rH run (sha `ed29ba4a...`, section "rH1 (not selected)") is kept for its
ideas only: it lost a shallow narrow channel and emitted a closed flat pit on the closed set.

## Closed verdict on the starting point, per class only (closed set v4)

| class | verdict |
|---|---|
| P1 channel | FAIL |
| P2 isobath-only channel | PASS |
| P3 shallow narrow channel | FAIL |
| P4 channel crossed by a missing-depth band | FAIL |
| P5 sounding-only channel | FAIL |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | PASS |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | PASS |

The P5 failure reproduces on open scenes (below). The starting point keeps the straight
sounding-only channel of `limit_controls8`, but loses every channel of `limit_controls9`.

## New open controls `limit_controls9/` (see its manifest; built with the closed-set recipes at a fresh seed)

- Positive: six sounding-only channels (P5): straight, width 100-170 m, relief 3-6 m, one end
  open (leaves the scene or joins a deeper basin), on a background tilted across the axis.
  No isobath is within 2 widths of the axis.
- Negative: three closed flat-bottom pits (N2), including pits that no isobath encloses.
- Measured on the starting point: every channel is found as one axis, but the axis lies
  30-80 m off the channel centre, coverage is 0.04-0.45 and the width ratio is 1.9-3.6. On a
  tilted background the found trough is shifted toward the deep side and merged with it. All
  three pits are rejected (0 axes, 0 cells).

## Targets for this round

1-10, 12-14, 16 and 17 stay. Add:
18. `limit_controls9`: every channel kept (coverage >= 0.80, IoU >= 0.40, width ratio 0.5-2.0);
    every no-channel scene 0 axes and 0 cells.
16 stays open for `o8_channel_noiso2_dx10`, the curved sounding-only channel: coverage 0.04 on
the starting point.
Every gate or estimator change must follow from the class definitions. For example, the channel
centre is the bed of the local trough relative to the background trend, not the deepest sounding.
Report its per-chart effect on the 11 real tune charts (target 17).
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
