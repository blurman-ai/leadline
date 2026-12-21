You are the independent critic for ticket #237 (leadline project), session 237-3, round rG. You did not see
the executors' or orchestrator's reasoning. Your scratch (a copy; read and run freely, write only
inside it) is:
`/home/localadm/projects/leadline/tmp/landform-experiment/F26_critic`
Do not read anything outside it (no ../F21, ../F23, ../F24, ../F25, ../F26, ../S236, ../S237, ../heldout, git,
project docs). Do not modify `axis_prototype.py`; write probes as new files. Do not ask questions.

Question under review (`AXIS_RULE_237.md` and addenda `_rC` … `_rG`; the class definitions are in `_rF`): accept channel axes from
chart soundings, source isobaths and TIN depth so that real shallow channels (FAIRWY 1698
Korabel'nyy Channel, a 1.6 m waterway) are kept without a global chart-depth quantile gate, while
triangulation-only shapes, basins, flat pits, pit chains and closed elongated depressions are
rejected. DRGARE/FAIRWY masks are evaluation truth only.

Candidate: `axis_prototype.py` (sha256 `7d3f7725...`), record `RESULTS.md` (rB … rG sections).
Earlier versions for comparison: `prior/` (rC, rF2). Orchestrator scorer logs for this candidate:
`rG1_tune.log`, `rG1_open.log`, `rG1_limits.log`, `rG1_cases.log`. Replay:
`python3 axis_eval.py --classifier axis_prototype.py --mode tune|controls [--controls
limit_controls|limit_controls2|...|limit_controls7]`, `python3 case_eval.py`,
`python3 nan_check.py --controls limit_controls2`.

Audit, with measurements:
1. Semantics of every gate added after rC (planform/lens, end-openness / closed-wall test,
   pit-chain continuity with the significance bar T) versus the class definitions in
   `AXIS_RULE_237_rF.md` (a channel is open at least at one end: it leaves the scene or connects to
   deeper or equal water). Find counterexamples: real open channels it deletes (open only into
   equal-depth water, open end crossed by a missing-depth band, shoaling open end, branch arms,
   coarse grids) and false channels it emits (closed flat or smooth pits of any outline, aspect up
   to 10; pit chains with rims only 30 % of relief above the floors). Build small synthetic probes (write grids and call `detect` directly
   with a sanitized chart; `F18/rA/chartio.py` documents the format).
2. Leakage / forbidden inputs: DRGARE/FAIRWY/DEPARE/WALL/LAND, control masks, chart or scene
   literals, per-chart overrides, or a global depth quantile acting as an axis gate.
3. Circular evidence and robustness: are the reported margins (target 10) and the ±10% invariance
   true? Replay them, and also try ±25%.
4. Reproduce the headline numbers (pooled P/R/IoU, no-label DRGARE 1,681, FAIRWY 1698 recall,
   case coverages, open controls).
5. Overfitting: thresholds tuned to the open controls; sensitivity of pooled metrics to each new
   gate (ablate one at a time).

Budget: 40 minutes. Write `CRITIC_REPORT_rG.md` in the scratch: verdict ACCEPT / ACCEPT_PARTIAL /
REJECT, numbered findings each with the measurement and replay command, reproduced numbers,
counterexamples, and limits. Finish by printing the verdict and the top findings.
