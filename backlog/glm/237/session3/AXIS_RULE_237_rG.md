# AXIS_RULE_237 addendum for session 237-3 round rG (orchestrator, before any rG candidate)

`AXIS_RULE_237.md` and addenda `_rC`, `_rD`, `_rE`, `_rF` stay in force, with the corrections below;
the class definitions in `_rF` are the written truth. The starting point is the best rF run
(`axis_prototype.py`, sha `760b0512...`; its method is the "rF" section of `RESULTS.md`).

## Correction of the older synthetic control sets

`axis_controls_open/`, `limit_controls/` and `limit_controls2/` were built before the class
definition was written. Their channels ended inside the scene at both ends, so by the definition
they were closed depressions. They are regenerated: the first end of every main channel now leaves
the scene. Branch arms are unchanged: they open into the main channel at the junction. No-channel
scenes are byte-identical. Scene names are unchanged. Any gate rationale that relied on
closed-at-both-ends positives is void. Targets 2, 3 and 5 refer to the regenerated sets.

## New open controls `limit_controls6/` (see its manifest)

- Positive: two channels with a branch arm that ends inside the scene and is open only through
  the junction with the main channel.
- Negative:
  - closed flat-bottom elliptic pits (aspect ~6 and 8.5);
  - large closed rectangular and capsule flat pits on coarse grids (dx 16-18, 1.8 km long);
  - a closed flat pit with a vertical step wall;
  - three pit chains whose rims are shallower than the floors by only 35-40 % of relief, one
    widely spaced.

## Closed verdict on the starting point, per class only

New closed battery built from the class definitions by a separate agent. The old closed set's
positives were also closed at both ends.

| class | verdict |
|---|---|
| P1 channel | FAIL |
| P2 isobath-only channel | FAIL |
| P3 shallow narrow channel | FAIL |
| P4 channel crossed by a missing-depth band | FAIL |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | FAIL |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | FAIL |

## Targets for this round

1-10, 12 and 13 stay, on the regenerated sets. Add:
14. `limit_controls6`: every no-channel scene 0 axes and 0 cells; both branch scenes keep both
    axes (coverage >= 0.80 per truth axis, IoU >= 0.40).
15. Positive classes should improve without losing N1-N4; work from the class definitions and the
    open controls only.
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
