# Research in Leadline

## Current direction

How can we identify and classify landform regions from the chart and its initial TIN?
Which parameters describe each region well enough to guide where points go and how heights settle?

The author's working sequence (2026-12-15) places classification and parameter estimation before
the [BRIEF §1.1](../BRIEF.md) loop. How regions inform placement, density, contour slope targets
and local relaxation is open to investigation.

The study can establish where classification and parameter estimates are reliable or ambiguous.
Claims about the resulting isobaths require observing the effect on the surface.

## Roles

The orchestrator owns the research question and the verdict under [AGENTS.md](../AGENTS.md).
Give a researcher the question in plain language and the decision it affects. A lab assistant
can take a precise measurement assignment. Keep setup and delivery instructions separate.
For idle runs, explicitly authorize fixing relevant bugs with tests, including crashes,
data preparation errors, leakage and broken measurements.

## The iteration (inside one ticket)

Start with the evidence. Look for a pattern, an unexpected result or a disagreement between
observations that would change the next decision. Check existing work in [the wiki](ALGO_WIKI.md)
and [public references](refs/README.md). Seek new published methods when the current ones stall.

Use rival explanations to design a discriminating experiment (J. R. Platt, *Strong Inference*,
Science 146, 1964). Before the run, note the predictions and check sounding in
`backlog/glm/<ticket>/LEDGER.md` with the sample, command, measurements and expected direction.
Keep the raw evidence and record what changed your mind. Distinguish observations from explanations
and author requirements. Preserve an unexpected finding even if the candidate lost overall.

Choose the cheapest informative test. For rapid exploration use small representative patches.
Python prototypes may live in `scratch/`. Check a promising method visually and quantitatively
on at least two distinct patches before porting it to C++ as an opt-in experiment.
Keep useful diagnostics in the project with a test that exposes the defect.

## Investigating anomalies

A run that finishes, a familiar input and an established test harness can all hide defects.
A surprising success, regression or disagreement is a reason to look closer. Reproduce a concrete
case and trace the relevant values through the input, TIN, feature, method and measurement.
Compare the implementation with the intended algorithm. Revisit the interpretation when another
explanation fits the evidence.

Choose the smallest experiment that can separate the plausible causes. A hand-checkable triangle,
a synthetic scene with a known answer, an independent calculation or a look at the same site
in plan and profile can expose different failures. Keep the raw observation. If you exclude or
correct an anomaly, record the reason and compare with and without the change when it could affect
the outcome. Genuine terrain and informative failures belong in the evidence.

When you find a defect in scope, demonstrate it, fix it and rerun the affected comparison. Use the
new result to continue the investigation while a feasible test can resolve an important uncertainty
within the budget. Scope any verdict to what you actually tested.

In [#221](../backlog/glm/221/LEDGER.md#2026-12-16--point-sampling-on-the-source-tin), the same TIN
gave 12.66664 m at a triangle centroid and 13.53069 m at the intended query point. Feeding the
centroid value into a point-based curvature calculation changed the local classification. Replaying
with point samples improved pit and bank recovery and exposed a separate channel failure.

## Self-check

- Verify the intervention reached the intended site. Check concrete cases against raw output.
  Inspect the worst sites of every candidate side by side, including the baseline and truth.
  Look at spacing, nesting, smoothness, mesh density and false extrema.
- Compare on a common nonempty sample. Verify order invariance and independent truth.
  Filter redundant DEPARE constraints and prevent hidden levels leaking through their bounds.
  Fix faulty measurements with tests and rerun affected comparisons. Confirm on fresh data.
- Before closing a research ticket or recording a conclusion, give one independent critic the
  question, evidence and replay commands. Save their finding before revealing the claim.
  When working alone without a fresh context, label the check “self-review”.
- Record durable method findings in [ALGO_WIKI.md](ALGO_WIKI.md) and significant dead ends or
  author corrections in [JOURNEY.md](JOURNEY.md) with date and commit. Continue within the
  assignment and budget while an experiment can resolve an outstanding decision.

## Map of existing eyes (what measures what)

Inspect the local TIN, profile and plan together. Extend the tools if they cannot show the cause.

| Eye | Population / question | Invocation |
|---|---|---|
| section_profile (#6/#158) | 1D vertical seabed cross-section $z(s)$ perpendicular to an isobath (full vs naive vs tension holdout) | `section_profile <chart> x1 y1 x2 y2 out.csv [n] [--compare-holdout H --tension-scale S ...]` |
| naive_worst_probe (#157) | per-sample hidden-isobath deviations + features + plan segments (`PLAN NAIVE`/`REF`) | `naive_worst_probe <chart> --out FILE --step 25 --no-fused [--tension ...]` |
| crossband_bench (#149) | 2-axis real ENC corpus (hidden-isobath shape + Band-5 `SOUNDG` over-depth guard) | `crossband_bench --coarse B4.chart --truth B5.chart --holdout 0 --variant ...` |
| point_lab | ONE point: why is z THIS (corner traces, window score) | `point_lab v2 --at X Y --z p1\|geo\|hss\|case1 [--method mls\|tangent\|ct]` |
| case1_profile | a cut: curve shape vs truth + normals + CT bracket | `case1_profile v2 <fixed> <r0> <r1> [step] [ins] [--axis x\|y]` |
| case1_field | whole v2 grid, bucketed by Case1 route; worst regression | `case1_field v2 [stride]` |
| worst_cell | per-cell argmax of naive error; estimators there | `worst_cell v2 5 5 [--method ...]` |
| geo_scoreboard (#131) | per-CATEGORY mean/worst/bracket + smoothness | `geo_scoreboard v2 [stride] [--methods ...]` |
| case1_cv | REAL charts, held-out at-sounding accuracy per class | `case1_cv data/enc/<CHART>.chart [foldK]` |
| profile_shape | is the between-contour profile learnable (t, znorm) | `profile_shape <v2\|chart> [bins]` |
| isobath_gate | cartographic isobath quality per family (IsoStats) | `isobath_gate [scene] [k]` |
| verif_gate | v2 thalweg geometry/depth + flat classes | `verif_gate [...]` |
| upscale_lab | MLS estimator lab: per-region reduction, dihedral, CV | `upscale_lab [--spots\|--real <chart>]` |
| wrinkle_diag | CT overshoot faces / oscillating edges on a real chart | `wrinkle_diag <sparse.chart>` |
| iso_quality `--iso` (#207) | whole product `.iso`: unsupported breaks per level + closed rings classified against the chart inside them (false islands, small-loop census) | `iso_quality --iso out.iso --chart <cell>.chart --worst 5 --gallery <dir>` then `python3 tools/plot_product_audit.py <dir>` |

See the tool headers for details and [VIEWER.md](VIEWER.md) for visual inspection.
