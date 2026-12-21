Follow-up task (same reading rules as before).

The orchestrator audited `closed_v3` (depth sampled from the TSV along the axis beyond each end).
In every positive scene neither end is open in the sense of the specification. The "opening" end
runs into the `end_basin` Gaussian, whose amplitude is only about 0.4-0.6 of the channel relief.
Beyond that end the depth decreases: for example from 17.9 m at the end to 12.3 m at 2 widths
beyond. So the channel ends in shallower water, and its floor-level contour closes there. The
specification requires "open at least at one end (it connects to deeper or equal water or leaves
the scene)". Your validator's openness check is too weak.

Please:
1. Make every positive channel open by construction at one end or more. Either the main axis
   leaves the grid (extend it past the border), or it ends in a basin whose depth at the junction
   and for >= 2 widths beyond is >= the channel floor depth there (equal or deeper water). Mix
   both kinds across scenes. Keep everything else of the class recipes (and the P2/P4 rules).
2. Strengthen the validator's openness check. For each positive scene and at least one axis end:
   either the end is within 2 dx of the grid border, or the analytic depth sampled along the
   axis direction from the end to 2 widths beyond never drops below (floor depth at the end -
   0.25 x relief).
3. Rebuild `S237/battery_v3/closed_v3/` (new seed, different from all earlier seeds) and build a
   NEW blind set `S237/battery_v3/final_blind3/` (another new seed, 3 scenes per class). Leave
   `final_blind2/` in place untouched. Validate both (24/24 each) and append sections to
   `VALIDATION.md` (names and classes only).
Do not ask questions; finish with the validation summary.
