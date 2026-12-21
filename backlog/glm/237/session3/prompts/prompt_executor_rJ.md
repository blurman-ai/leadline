You are an executor for leadline ticket #237 (accept channel axes from chart depths and isobaths
without a global depth-quantile gate), multi-role research session 237-3, round rJ. Your scratch is the
current working directory; work only inside it. Do not ask questions and do not stop with open
defects while budget remains.

Read first: `AXIS_RULE_237.md` (question, contract, constraints, targets 1–4), `AXIS_RULE_237_rD.md`,
`AXIS_RULE_237_rE.md`, `AXIS_RULE_237_rF.md` (class definitions), `AXIS_RULE_237_rG.md`,
`AXIS_RULE_237_rH.md` (class extension P5), `AXIS_RULE_237_rI.md`, `AXIS_RULE_237_rJ.md` (this round: closed verdict, new open set and targets; it
overrides earlier addenda where they conflict), `RESULTS.md` (previous executors rB … rI),
`PRIOR_R2.md`, then `axis_prototype.py` (= best rI, the current state) and the control manifests
(`axis_controls_open/`, `limit_controls/`, `limit_controls2/`, `limit_controls3/`, `limit_controls4/`, `limit_controls5/`, `limit_controls6/`, `limit_controls7/`, `limit_controls8/`, `limit_controls9/`, `limit_controls10/`, `cases.json`).

Mission: continue the evolving `axis_prototype.py` until every hard target in both rule files is met.
You own the method; every gate must follow from the meaning of the class and be shown on at least two
different open scenes. An honest measured negative result is acceptable.

Open tools (training signal, not the verdict):
- `python3 case_eval.py --classifier axis_prototype.py`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls [--controls limit_controls|limit_controls2|limit_controls3|limit_controls4|limit_controls5|limit_controls6|limit_controls7|limit_controls8|limit_controls9|limit_controls10] --out runs --tag T`
- `python3 nan_check.py --classifier axis_prototype.py --controls limit_controls2`
- `python3 axis_eval.py --classifier axis_prototype.py --mode tune --out runs --tag all_tune` (~1 min)

Budget: 55 minutes wall-clock; the harness kills the run at 60. First measurable variant within
~15 minutes. After each change run all open tools and try to break the change; record rejected
variants with causes. Append a section to `RESULTS.md` named after this run: method with every
threshold, unit and class reason; version table (cases, controls, limits 1–10, per-chart tune effect, NaN check, decision-margin table, 11-chart
pooled P/R/IoU, corrected, no-label DRGARE, AU 2281 recall, runtime); target status; limits. End with
the final `axis_prototype.py` sha256.
