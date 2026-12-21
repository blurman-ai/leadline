You are the battery generator for leadline ticket #237. You build synthetic test scenes from a
written class specification. You do not design or see any channel detector.

Read: `/home/localadm/projects/leadline/tmp/landform-experiment/S237/CLASS_SPEC_237.md` (the only
definition of the classes). For the build pipeline you may read and import
`/home/localadm/projects/leadline/tmp/landform-experiment/S236/make_axis_controls.py`,
`/home/localadm/projects/leadline/tmp/landform-experiment/S237/make_limit_controls.py` (function
`build`: `snd_drop`, `nan_pred`, `snd_step`) and the previous generator
`/home/localadm/projects/leadline/tmp/landform-experiment/S237/battery_v2/make_battery_v2.py`
(code only: do NOT open `battery_v2/closed/`, `battery_v2/final_blind/` or `VALIDATION.md`).

Do NOT read: anything under `tmp/landform-experiment/F*`, `S237/cand`, `S237/orch`, `S237/closed*`,
`S237/limit_controls`, `S237/battery_v2/closed`, `S237/battery_v2/final_blind`, `S236/candidate_rA`,
`S236/closed_controls`, `heldout/`, `backlog/`, git history, or any `axis_prototype*.py`.

Task: a NEW final blind set only. Write the generator as
`/home/localadm/projects/leadline/tmp/landform-experiment/S237/battery_v3/make_battery_v3.py` and its
output into `S237/battery_v3/final_blind2/` with a `manifest.json` in the same format as the previous
generator (`{"scenes": {name: {...}}}`, keys `name, kind, class, nx, ny, dx, x0, y0, chart, tsv,
truth_mask, axes`, plus NaN geometry for P4). 3 scenes per class (24 scenes). Use a new fixed seed
and parameters that differ from the previous generator's seeds. Spread parameters across each
class's full range, including its harder corners: N2 with rectangular and capsule (stadium)
outlines as well as elliptic ones, aspect up to 10; N3 aspect 6-10; N4 with the minimum rim
condition; P1 with a branch; P2 wide and gentle; P3 near the minimum relief; P4 with the band at
40-60 degrees and at 80-90 degrees. Every positive channel must be open at least at one end, as the
specification requires.

Validate before finishing and write `S237/battery_v3/VALIDATION.md`:
- every chart has >= 2 contour levels and soundings; every TSV loads with the grid size of its
  manifest;
- positive classes: truth mask non-empty, truth axis inside the grid, the analytic floor deeper
  than both banks along the axis (sample it), open at least at one end (the axis reaches the grid
  border or deeper/equal water), length >= 6 x width; P2: no sounding within 2 widths of the axis;
  P4: NaN band present in `z_p1` and crossing the truth axis;
- negative classes: empty truth mask; N2/N3 closed (the feature does not touch the grid border);
  N4 rims between pits shallower than floors by >= 30 % relief;
- list only scene names and classes, not parameters.
Fix any scene that fails validation. Budget 45 minutes. Do not ask questions; finish with the
VALIDATION summary.
