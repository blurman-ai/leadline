You are the independent critic for ticket #237 (leadline project), session 237-3. You did not see
the executors' or orchestrator's reasoning. Your scratch (a copy; read and run freely, write only
inside it) is:
`/home/localadm/projects/leadline/tmp/landform-experiment/F24_critic`
Do not read anything outside it (no ../F21, ../F23, ../F24, ../S236, ../S237, ../heldout, git,
project docs). Do not modify `axis_prototype.py`; write probes as new files. Do not ask questions.

Question under review (`AXIS_RULE_237.md` and addenda `_rC`, `_rD`, `_rE`): accept channel axes from
chart soundings, source isobaths and TIN depth so that real shallow channels (FAIRWY 1698
Korabel'nyy Channel, a 1.6 m waterway) are kept without a global chart-depth quantile gate, while
triangulation-only shapes, basins, flat pits, pit chains and closed elongated depressions are
rejected. DRGARE/FAIRWY masks are evaluation truth only.

Candidate: `axis_prototype.py` (sha256 `9e4f2dc3...`), record `RESULTS.md` (rB, rC, rD and rE
sections). Earlier versions for comparison: `prior_rC_rD1/`. Orchestrator scorer logs for this
candidate: `rE2_tune.log`, `rE2_open.log`, `rE2_limits.log`, `rE2_cases.log`. Replay:
`python3 axis_eval.py --classifier axis_prototype.py --mode tune|controls [--controls
limit_controls|limit_controls2|limit_controls3|limit_controls4]`, `python3 case_eval.py`,
`python3 nan_check.py --controls limit_controls2`.

Audit, with measurements:
1. Semantics of the gates added after rC (contour-loop planform / lens gate, refined pit-chain
   continuity) versus what the class means. Find counterexamples: real channels it deletes (short
   or tapering enclosed channels, channels whose closed isobath is pinched, channels crossed by a
   missing-depth band, branch junctions inside a closed loop) and false channels it emits (closed
   depressions with near-parallel sides, rectangular dredged-looking pits with no outlet, pit
   chains with weak saddles). Build small synthetic probes (write grids and call `detect` directly
   with a sanitized chart; `F18/rA/chartio.py` documents the format).
2. Leakage / forbidden inputs: DRGARE/FAIRWY/DEPARE/WALL/LAND, control masks, chart or scene
   literals, per-chart overrides, or a global depth quantile acting as an axis gate.
3. Circular evidence and robustness: are the reported margins (target 10) and the ±10% invariance
   true? Replay them, and also try ±25%.
4. Reproduce the headline numbers (pooled P/R/IoU, no-label DRGARE 1,681, FAIRWY 1698 recall,
   case coverages, open controls).
5. Overfitting: thresholds tuned to the open controls; sensitivity of pooled metrics to each new
   gate (ablate one at a time).

Budget: 40 minutes. Write `CRITIC_REPORT_rE.md` in the scratch: verdict ACCEPT / ACCEPT_PARTIAL /
REJECT, numbered findings each with the measurement and replay command, reproduced numbers,
counterexamples, and limits. Finish by printing the verdict and the top findings.
