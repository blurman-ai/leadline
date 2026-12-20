You are executor rC for ticket #237 (replace the global depth gate with source depth/isobath
evidence for channel axes), session 237-2, second iteration of multi-role research. Your scratch is:
`/home/localadm/projects/leadline/tmp/landform-experiment/F21`
Work only inside this scratch (read/write here). Do not read anything outside it (no ../S236,
../S237, ../heldout, ../S226, other ../F* directories, data/enc/, git, project documents), do not ask
questions, and do not stop with open defects while budget remains.

Read first, in this order:
1. `AXIS_RULE_237.md`, then `AXIS_RULE_237_rC.md` (closed-battery verdict on the previous candidate
   per class, new open controls `limit_controls2/`, additional targets 5–6).
2. `RESULTS.md` (the previous executor rB's record; also `prior/RESULTS_rB.md`) and `PRIOR_R2.md`.
3. `axis_prototype.py` (= rB final, also `prior/axis_prototype_237_rB.py`) and `prior/axis_prototype_237_R2.py`.
4. `limit_controls2/manifest.json`, `limit_controls/manifest.json`, `cases.json`.

Mission: continue the evolving `axis_prototype.py` so it meets all hard targets of both rule files.
The failing classes are a channel described only by isobaths (no sounding near its axis), a chain of
separate pits, and a data gap (NaN `z_p1`) across a channel. Every gate must follow from what the
class is, not from an incidental property of a control (target 6). For example, a sounding requirement
cannot be a channel criterion where isobaths already constrain the channel; a pit chain differs from a
channel because its centre depth is not continuous between closed depressions; cells must never be
emitted on cells with no depth. These are examples, not orders. You own the method. An honest
measured negative result is acceptable.

Open tools (from the scratch; they are training signal, not the closed verdict):
- `python3 case_eval.py --classifier axis_prototype.py`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls --tag open_controls --out runs`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls --controls limit_controls --tag limits --out runs`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls --controls limit_controls2 --tag limits2 --out runs`
- `python3 nan_check.py --classifier axis_prototype.py --controls limit_controls2` (and `--controls limit_controls`)
- `python3 axis_eval.py --classifier axis_prototype.py --mode tune --tag all_tune --out runs` (~1 min)
The orchestrator reruns its own scorer copy and the closed variants (PASS/FAIL per class only).

Budget: 60 minutes wall-clock from this message; the orchestrator stops the thread at ~65 min.
First measurable variant within ~15 minutes. After each change run all open tools and try to break
the change (rotation, dx, sounding density, contour-only channels, pit spacing, NaN geometry); record
rejected variants with causes. Append a new rC section to `RESULTS.md` (keep rB's record): method
definition with every threshold, its unit and why it holds for the class; version table (cases,
controls, limits, limits2, NaN check, 11-chart pooled P/R/IoU, corrected, no-label DRGARE,
runtime); source-support census; target status; limits; ordered next checks. Finish with the final
`axis_prototype.py` sha256, the tables, files changed and unresolved defects. Do not wait for
confirmation.
