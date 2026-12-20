You are the independent critic for ticket #237 (leadline project), session 237-2. You did not see
the executors' or orchestrator's reasoning. Your scratch (a copy; read and run freely, write only
inside it) is:
`/home/localadm/projects/leadline/tmp/landform-experiment/F21_critic`
Do not read anything outside it (no ../F21, ../S236, ../S237, ../heldout, git, project docs). Do not
modify `axis_prototype.py`; write probes as new files. Do not ask questions.

Question under review (`AXIS_RULE_237.md`, `AXIS_RULE_237_rC.md`): accept channel axes/sections from
chart soundings, source isobaths and TIN depth so that real shallow channels (FAIRWY 1698
Korabel'nyy Channel, a 1.6 m waterway) are kept without a global chart-depth quantile gate, while
triangulation-only shapes (a TIN wedge between dry walls with no observation inside), basins, flat
pits and pit chains are rejected. DRGARE/FAIRWY masks are evaluation truth only.

Candidate: `axis_prototype.py` (sha256 `9d6d99fe...`), record `RESULTS.md` (rB and rC sections),
prior candidates in `prior/`. Orchestrator scorer logs for this candidate: `rC1_tune.log`,
`rC1_open.log`, `rC1_limits.log`, `rC1_cases.log`. Replay: `python3 axis_eval.py --classifier
axis_prototype.py --mode tune|controls [--controls limit_controls|limit_controls2]`,
`python3 case_eval.py`, `python3 nan_check.py --controls limit_controls2`.

Audit, with measurements:
1. Semantics: what each gate really selects (sounding/bracket support, CATZOC A1 bar, bridging,
   hump, plateau-rim, pit-chain continuity, compact closed-isobath loop, NaN bridging/masking)
   versus what the class means. Find counterexamples: real channels it would delete (e.g. a channel
   inside a closed deeper contour, a dredged channel with no soundings, a channel ending in a basin)
   and false channels it would emit (e.g. elongated closed pits, depressions along a contour, TIN
   wedges). Build small synthetic probes if useful (you can write grids and call `detect` directly
   with a sanitized chart written by you; `F18/rA/chartio.py` documents the format).
2. Leakage / forbidden inputs: any use of DRGARE/FAIRWY/DEPARE/WALL/LAND, control masks, chart or
   scene literals, per-chart overrides, or a global depth quantile acting as an axis gate.
3. Circular evidence: is any reported support measured by the same quantity that gates it? Are the
   named-case results robust (try small perturbations: width, sounding window, threshold ±25%)?
4. Reproduce the headline numbers (pooled P/R/IoU, no-label DRGARE 1,681, FAIRWY 1698 recall,
   case coverages, open controls).
5. Overfitting: do thresholds look tuned to the open controls (e.g. the no-label total landing
   exactly on the 1,681 bar)? Sensitivity of pooled metrics to each new gate (ablate one at a time).

Budget: 40 minutes. Write `CRITIC_REPORT_rC.md` in the scratch: verdict ACCEPT / ACCEPT_PARTIAL /
REJECT, numbered findings each with the measurement and replay command, reproduced numbers,
counterexamples, and limits. Finish by printing the verdict and the top findings.
