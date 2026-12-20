# AXIS_RULE_237 addendum for executor rC (orchestrator, 2026-12-21, before any rC candidate)

All of `AXIS_RULE_237.md` stays in force (question, contract, constraints, hard targets 1–4, stretch).

## Closed-battery verdict on rB (`axis_prototype.py` sha `1adfc9c5...`, see RESULTS.md)

Per class only (no closed numbers or geometry):

| class | verdict |
|---|---|
| channel (bend / branch / rotation / other dx) | **FAIL** |
| no-channel basin / flat | PASS |
| closed flat-bottom pit | PASS |
| pit chain | **FAIL** |
| shallow narrow channel | PASS |
| data gap across a channel | **FAIL** |

The orchestrator reproduced each failing class on new OPEN constructed controls in
`limit_controls2/` (`manifest.json`), built from the class definitions with the same chart pipeline:
- `o2_contour_channel_dx10`: bent 160 m channel whose soundings within 320 m of the axis are absent;
  the channel is described by contour tongues only. Truth: channel.
- `o2_pitchain_dx12`: four round pits in a line. Truth: no channel.
- `o2_nanoblique_dx12`: 180 m channel crossed obliquely by a 70 m NaN strip in `z_p1`. Truth:
  channel; no cell may lie on a NaN cell.
- `o2_flatpit_snd_dx12`: flat-bottom pit with soundings on its floor. Truth: no channel (rB passes,
  R2 fails: keep it passing).

## Additional hard targets for rC

5. `python3 axis_eval.py --mode controls --controls limit_controls2`: `o2_contour_channel_dx10`
   retained (coverage >= 0.80, IoU >= 0.40); `o2_pitchain_dx12` and `o2_flatpit_snd_dx12` 0 axes;
   `o2_nanoblique_dx12` IoU >= 0.40 and `python3 nan_check.py --controls limit_controls2` reports
   0 cells on NaN (also 0 for `--controls limit_controls`).
6. A fix must follow from the class meaning (what a channel / pit chain / data gap is), not from a
   property that happens to hold on a control (for example "has a sounding somewhere"). State for every
   gate why it is true for the class, and show it on at least two different open scenes.
