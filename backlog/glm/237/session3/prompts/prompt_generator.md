You are the battery generator for leadline ticket #237. You build synthetic test scenes from a
written class specification. You do not design or see any channel detector.

Read: `/home/localadm/projects/leadline/tmp/landform-experiment/S237/CLASS_SPEC_237.md` (the only
definition of the classes), and for the build pipeline only:
`/home/localadm/projects/leadline/tmp/landform-experiment/S236/make_axis_controls.py` (grid ->
`build/labs/grid_to_chart` -> chart sanitization -> `build/labs/regions_bench` TSV) and
`/home/localadm/projects/leadline/tmp/landform-experiment/S237/make_limit_controls.py` (function
`build`, which also supports removing soundings by predicate `snd_drop`, NaN geometry `nan_pred`,
sounding step `snd_step`). You may import these helpers.

Do NOT read: anything under `tmp/landform-experiment/F*`, `S237/cand`, `S237/orch`, `S237/closed*`,
`S237/limit_controls`, `S236/candidate_rA`, `S236/closed_controls`, `heldout/`, `backlog/`, git
history, or any `axis_prototype*.py`.

Write your generator as `/home/localadm/projects/leadline/tmp/landform-experiment/S237/battery_v2/make_battery_v2.py`
and its output into `S237/battery_v2/closed/` and `S237/battery_v2/final_blind/`, each with a
`manifest.json` as described in the specification (`{"scenes": {name: {...}}}`, keys `name, kind,
class, nx, ny, dx, x0, y0, chart, tsv, truth_mask, axes`, plus NaN geometry for P4). Choose the
parameters yourself within the specification ranges using a fixed random seed per set, so every scene
differs. Cover every class: closed >= 3 scenes per class, final_blind 2 per class.

Validate before finishing, and write `S237/battery_v2/VALIDATION.md`:
- every chart has >= 2 contour levels and soundings; every TSV loads with the grid size of its manifest;
- positive classes: truth mask non-empty, truth axis inside the grid, the analytic floor deeper than
  both banks along the axis (sample it); P2: no sounding within 2 widths of the axis; P4: NaN band
  present in `z_p1` and crossing the truth axis;
- negative classes: empty truth mask; N2/N3 closed (the feature does not touch the grid border), N4
  rims between pits shallower than floors by >= 30 % relief;
- list every scene with its class and parameters (closed set only; for final_blind list only names and
  classes, not parameters).
Fix any scene that fails validation. Budget 45 minutes. Do not ask questions; finish with the
VALIDATION summary.
