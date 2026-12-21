# AXIS_RULE_237 addendum for session 237-3 round rE (orchestrator, before any rE candidate)

`AXIS_RULE_237.md`, `AXIS_RULE_237_rC.md` and `AXIS_RULE_237_rD.md` stay in force. The starting
point is the best rD run (`axis_prototype.py`, sha `a0acd39b...`; its method is the "rD" section of
`RESULTS.md`).

## Closed verdict on the starting point, per class only (closed battery v2)

| class | verdict |
|---|---|
| P1 channel (bends, branches, any rotation, dx 8-20) | FAIL |
| P2 isobath-only channel (no soundings inside the channel) | FAIL |
| P3 shallow narrow channel (incl. drying banks) | FAIL |
| P4 channel crossed by a missing-depth band | FAIL (one scene more than before this rD change) |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | PASS |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | PASS |

The orchestrator reproduced part of the P4 failure class on open data and added open controls
`limit_controls4/` (manifest describes each scene). They contain channels that end inside the scene
(every isobath around them is a closed loop), some on a level surround, some low-relief (3-3.5 m),
some with irregular banks, several crossed by a missing-depth band (`z_p1 = NaN`), and the same
channels without the band.

## Targets for this round

1-8 stay. Add:
9. `limit_controls4`: every scene keeps its channel (coverage >= 0.80, IoU >= 0.40) and puts 0
   cells on NaN.
10. Decision margin: every accept/reject gate added after rC must keep each open scene (all control
    sets) at least 10 % away from its threshold, and the open results must not change when each
    such threshold moves by +-10 %. Report a table: gate, threshold, closest open scene, its value,
    and the margin.
11. Positive classes P1-P4 should improve without losing N1-N4. You get no closed scene data; work
    from the class descriptions above and the open controls.
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
