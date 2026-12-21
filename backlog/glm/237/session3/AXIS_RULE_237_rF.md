# AXIS_RULE_237 addendum for session 237-3 round rF (orchestrator, before any rF candidate)

`AXIS_RULE_237.md` and addenda `_rC`, `_rD`, `_rE` stay in force, with the corrections below. The
starting point is the best rE run (`axis_prototype.py`, sha `9e4f2dc3...`, "rE" section of
`RESULTS.md`).

## Class definitions (the written truth for every synthetic control)

- A **channel** is an elongated depression whose floor is deeper than both banks along its whole
  length, that is **open at least at one end** (it connects to deeper or equal water or leaves the
  scene), with length >= 6 x width. Variants: straight, bent, one branch; isobath-only (no
  soundings near the axis); shallow narrow (relief 1.2-2 m, banks may be drying); crossed by a
  missing-depth band (no cell may lie on NaN, the channel outside the band is still found).
- Not channels: a smooth basin, tilted plane or flat; a **closed flat-bottom pit** of aspect 1-10
  (any shape, including rectangular or capsule outlines, with or without floor soundings); a
  **smooth closed elongated depression** of aspect 3-10; a **pit chain** (separate closed pits on a
  line, the rims between them shallower than the floors).

## Correction of `limit_controls4`

The rE version of `limit_controls4` had channels closed at **both** ends. By the definition above
those are closed depressions, not channels; that was an orchestrator error. `limit_controls4` is
regenerated: the first end of every channel now leaves the scene, the other end stays inside
(scene names `o4_onesided_*`, `o4_flat_low_*`, `o4_rough_gap_*`). The rE rationale "a
parallel-sided closed loop is a channel" does not follow from the class definition.

## Closed verdict on the starting point, per class only (closed battery v2)

| class | verdict |
|---|---|
| P1 channel | FAIL |
| P2 isobath-only channel | FAIL |
| P3 shallow narrow channel | FAIL |
| P4 channel crossed by a missing-depth band | FAIL |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | PASS |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | PASS |

An independent critic found two defects of the starting point on open probes; the orchestrator
reproduced both in the new open set `limit_controls5/` (see its manifest):
- closed flat-bottom pits with parallel sides (rectangular or capsule outline, aspect 5-9) are
  emitted as channels (all earlier versions do this too);
- a pair of narrow closed pits joined by an isthmus whose centre is only 0.25-0.3 m below bank
  level is emitted as one channel (new in rE; rC rejects it).
`limit_controls5` also holds a positive guard: a flat-floored, rectangular-section channel with the
same cross-section as the pits, open at one end.

## Targets for this round

1-8 and 10 stay (target 10 now over all seven open sets). Target 9 refers to the corrected
`limit_controls4`. Add:
12. `limit_controls5`: every no-channel scene 0 axes and 0 cells; `o5_dredged_open_dx10` retained
    (coverage >= 0.80, IoU >= 0.40).
13. Every gate must follow from the class definitions above and be shown on at least two different
    open scenes; no decision may hinge on a quantity smaller than the significance floor the rule
    already uses (CATZOC A1, 0.5 m + 1 % depth).
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
