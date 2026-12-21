# AXIS_RULE_237 addendum for session 237-3 round rJ (orchestrator, before any rJ candidate)

`AXIS_RULE_237.md` and addenda `_rC` … `_rI` stay in force. Starting point: the best rI run
(`axis_prototype.py`, sha `0a03cbef...`, section "#237 executor rI — tilted-background
sounding-only channels" of `RESULTS.md`). The two other rI runs are kept for their ideas
("rI1/rI2 (not selected)"). rI1 lost two shallow channels on the open sets. rI2 has one more
closed-set failure.

## Closed verdict on the starting point, per class only (closed set v4)

| class | verdict |
|---|---|
| P1 channel | FAIL |
| P2 isobath-only channel | PASS |
| P3 shallow narrow channel | PASS |
| P4 channel crossed by a missing-depth band | FAIL |
| P5 sounding-only channel | FAIL |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | PASS |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | PASS |

## New open controls `limit_controls10/` (see its manifest)

Curved sounding-only channels and bent closed troughs; the contour interval is coarser than the
relief, and no isobath lies within 2 widths of a channel axis.

- Positive: four bent channels (quadratic bends of different strength, one S-bend), width
  120-160 m, relief 3-4 m, one end leaves the scene.
- Negative: two bent closed troughs (one flat-bottom, one smooth), both ends inside the scene.
- Measured on the starting point: each bent channel is emitted as one axis that cuts the chord
  of the bend. The axis is 120-420 m (median) from the true centreline and coverage is 0.02-0.12.
  The sounding-only path is effectively straight. The same defect loses `o8_channel_noiso2`
  (target 16). Both troughs are rejected (0 axes).

## Targets for this round

1-10, 12-14, 16-18 stay. Add:
19. `limit_controls10`: every channel kept (coverage >= 0.80, IoU >= 0.40, width ratio 0.5-2.0);
    both troughs 0 axes and 0 cells.

A sounding-only axis must follow the trough of the residual depth (relative to the background
trend) section by section, as the isobath-supported path does. Closure must follow the class
definition: a bent trough that ends inside the scene at both ends is closed.
Report the per-chart effect on the 11 real tune charts (target 17).
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
