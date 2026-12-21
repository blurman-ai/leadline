# AXIS_RULE_237 addendum for session 237-3 round rH (orchestrator, before any rH candidate)

`AXIS_RULE_237.md` and addenda `_rC` … `_rG` stay in force; the class definitions in `_rF` are
extended below. Starting point: the best rG run (`axis_prototype.py`, sha `7d3f7725...`, "rG"
section of `RESULTS.md`).

## Class definitions, extension

- **Sounding-only channel** (positive): a channel (open at least at one end, length >= 6 widths)
  whose relief is smaller than the chart contour interval, so that no source isobath crosses it
  within 2 widths of its axis; it is visible only through soundings (normal density) and the TIN.
  Real charts often show channels this way.
- **Closed flat-bottom pit** (negative) includes pits that no isobath encloses (contour interval
  coarser than the pit relief); they are visible only through soundings and the TIN.

## Closed verdict on the starting point, per class only (spec-consistent closed set v4, P5 included)

| class | verdict |
|---|---|
| P1 channel | FAIL |
| P2 isobath-only channel | PASS |
| P3 shallow narrow channel | FAIL |
| P4 channel crossed by a missing-depth band | FAIL |
| P5 sounding-only channel | FAIL |
| N1 basin / flat | PASS |
| N2 closed flat-bottom pit | FAIL |
| N3 smooth closed elongated depression | PASS |
| N4 pit chain | PASS |

## Independent critic on the starting point (class level)

- The closed-depression rejection only acts when bracketing isobaths enclose the feature. A flat
  pit that no isobath encloses can be emitted as one or two channels.
- On the 11 real tune charts, no gate added after rC changes any output. The gains so far are on
  synthetic classes only.
- The scene-wide term `0.02*z_rng` inside the significance bar T acts as an acceptance knob on
  real charts. A larger coefficient drops pooled recall below the 0.28 bar.

## New open controls

- `limit_controls7/`: channels whose open end joins a basin deeper than the channel floor
  (positive).
- `limit_controls8/`: contour interval coarser than the feature relief.
  - Negative: flat-bottom pits (rectangle aspect 3.5 and 8, capsule aspect 5).
  - Positive: two sounding-only channels.

  Every earlier version loses both channels and emits the capsule pit.

## Targets for this round

1-10 and 12-14 stay. Add:
16. `limit_controls8`: no-channel scenes 0 axes and 0 cells; both channels kept (coverage >= 0.80,
    IoU >= 0.40). `limit_controls7`: every channel kept (coverage >= 0.80, IoU >= 0.40).
17. Report the effect of every change on the 11 real tune charts (cells, intersection, no-label
    DRGARE, recall) per chart; a change that only acts on synthetic scenes must still be justified
    by the class definitions.
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
