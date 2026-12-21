Follow-up task (same reading rules as before; do not open battery_v2/*, final_blind2, final_blind3).

The specification `S237/CLASS_SPEC_237.md` was extended (the previous text is kept as
`CLASS_SPEC_237_v1.md`):
- new positive class **P5 sounding-only channel**: no source isobath crosses the channel within 2
  widths of its axis, because the contour interval is coarser than the relief;
- **N2** must include at least one scene per set where no isobath encloses the pit;
- the "at least 2 levels cut the feature" rule is waived for P5 and those N2 scenes.
Read the changed text.

Please extend `make_battery_v3.py` (and the validator):
- P5 recipe: as P1 with relief 3-6 m, open at one end by your current construction, with a contour
  level set such that no contour segment lies within 2 widths of the axis. Background contours
  elsewhere stay open lines. Validator: assert no CONTOUR segment within 2 w of the axis, soundings
  present near the axis, plus all P1 checks including openness.
- N2: at least one scene per set with no contour loop enclosing the pit. Validator: no CONTOUR
  segment within the pit's support region.

Build two new sets with new seeds (different from every earlier seed):
- `S237/battery_v3/closed_v4/`: 3 scenes per class, P1-P5 and N1-N4 (27 scenes);
- `S237/battery_v3/final_blind4/`: 3 scenes per class (27 scenes).
Validate both and append sections to `VALIDATION.md` (names and classes only). Do not ask
questions; finish with the validation summary.
