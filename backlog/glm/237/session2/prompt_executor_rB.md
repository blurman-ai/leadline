You are executor rB for ticket #237 (replace the global depth gate with source depth/isobath
evidence for channel axes), session 237-2 in multi-role research. Your scratch is:
`/home/localadm/projects/leadline/tmp/landform-experiment/F21`
Work only inside this scratch (read/write here). Do not read anything outside it (no ../S236,
../S237, ../heldout, ../S226, other ../F* directories, data/enc/, git, project documents), do not ask
questions, and do not stop with open defects while budget remains.

Read first, in this order:
1. `AXIS_RULE_237.md` — question, contract, hard constraints, written targets, budget.
2. `PRIOR_R2.md` and `prior/RESULTS_236.md` — what the previous candidates did and where they fail.
3. `prior/axis_prototype_237_R2.py` (= current `axis_prototype.py`), `prior/axis_prototype_236_final.py`.
4. `F18/rA/tune/manifest.json`, `F18/rA/chartio.py` (chart format), `axis_controls_open/manifest.json`,
   `limit_controls/manifest.json`, `cases.json`.

Mission: produce the best answer to the question in `AXIS_RULE_237.md` in one evolving file
`axis_prototype.py` (`detect(feat, scene)` per the contract). Accept channel axes/sections by evidence
from the chart's own soundings and isobaths (plus TIN depth), with no global chart-depth quantile gate;
keep observation-supported shallow channels, reject triangulation-only shapes. You own the method
(for example: per-section sounding/isobath support, centre-vs-bank tests on source observations,
width vs local source spacing, contour topology such as closed rings vs open tongues, sounding chains
along the axis — examples, not orders). The main open defects of the prior are the flat-bottomed closed
pit false axes, the AU439145 recall loss and the weak relief measure on narrow channels. An honest
measured negative result is acceptable; never claim an axis the data do not support.

Run the open tools freely as training signal (from the scratch):
- `python3 case_eval.py --classifier axis_prototype.py`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls --tag open_controls --out runs`
- `python3 axis_eval.py --classifier axis_prototype.py --mode controls --controls limit_controls --tag limits --out runs`
- `python3 axis_eval.py --classifier axis_prototype.py --mode tune --tag all_tune --out runs` (~2–3 min; `--keys au439145` for one chart)
They are not the closed verdict; the orchestrator reruns its own copy plus closed synthetic variants
unseen by you (PASS/FAIL per class only).

Budget: 60 minutes wall-clock from this message; the orchestrator stops the thread at ~65 min.
First measurable variant with case_eval + controls within ~15 minutes; note elapsed time when hard
targets are met. After each change run the open tools and try to break your change (rotation, dx,
no-channel, closed pits, sparse soundings, NaN, dry flanks); record rejected variants with causes.
Keep `RESULTS.md` current: method definition with every threshold and its unit/source, version table
with measurements (cases, controls, limits, 11-chart pooled P/R/IoU, corrected, no-label DRGARE,
runtime), source-support census, rejected hypotheses, target status, limits, ordered next checks.
Finish with the final `axis_prototype.py` sha256, the tables, files changed and unresolved defects.
Do not wait for confirmation.
