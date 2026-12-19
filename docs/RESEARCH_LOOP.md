# Research in Leadline

## Current direction

How can we identify and classify landform regions from the chart and its initial TIN?
Which parameters describe each region well enough to guide where points go and how heights settle?

The author's working sequence (2026-12-15) places classification and parameter estimation before
the [BRIEF §1.1](../BRIEF.md) loop. How regions inform placement, density, contour slope targets
and local relaxation is open to investigation.

The study can establish where classification and parameter estimates are reliable or ambiguous.
Claims about the resulting isobaths require observing the effect on the surface.

## Research modes

Both modes use the same iteration, tools and evidence files below. Choose the mode when the ticket
starts, write the choice in the ticket note, and record a switch when one happens.

| | Single-model investigation | Multi-role research |
|---|---|---|
| Who | one agent owns the question, the work and the check | orchestrator owns question, verification and verdict; executor writes the candidate; optional critic audits semantics. Roles are separate contexts and may use different models (e.g. strong orchestrator, cheap fast executor restarted per iteration from artifacts) |
| When to choose | exploration, diagnosis, hypothesis building, small changes, questions where a wrong answer is cheap to detect and nothing depends on it | any claim that depends on a verifier that did not see the reasoning: tuning against a fixed benchmark or evaluation, "works on unseen scenes or charts", promotion or default changes, a measured ceiling or dead end another team will rely on |
| Check | the agent's own tests and battery; label the check "self-review" ([AGENTS.md](../AGENTS.md)) | orchestrator reruns the scorer and keeps an own battery; the executor runs only open tests; closed battery and staged blind data stay outside the executor sandbox |
| Blind data | none; all charts visible | blind maps in a closed zone, orchestrator-only, every access journaled |
| Evidence that counts | committed tests, tools and measurements; verdict taken on self-review unless a critic can be run | harness-written `results.tsv` (not the executor's report), open and closed battery verdicts, mutation-set verdict, critic audit |

The default is single-model. Switch to multi-role when the answer must survive a verifier that did
not see the reasoning, or after a single-model run tuned rules that then failed on a fresh scene or
chart. Do not run multi-role machinery for exploration: the orchestrator returns a narrowed question
to single-model mode. The orchestrator does not write the classifier in multi-role mode; the executor
does not read the closed battery or blind data in either direction.

## Roles

The orchestrator owns the research question and the verdict under [AGENTS.md](../AGENTS.md).
Give a researcher the question in plain language and the decision it affects. A lab assistant
can take a precise measurement assignment. Keep setup and delivery instructions separate.
For idle runs, explicitly authorize fixing relevant bugs with tests, including crashes,
data preparation errors, leakage and broken measurements.

### Orchestrator (lead researcher)

- Sets the iteration: measurable target, time and run budget, prompt to the executor.
- Owns the independent verification tools and writes them itself; a check written by the author of
  the solution is not verification.
- Holds the blind data (`heldout/`), isolates the executor from it, and journals every access:
  when, which map, what was decided from it. A blind map is spent once used.
- Reads a single run as one sample: the same prompt scored 32/32 and 25/32 on two runs. Conclusions
  come from a series (3-5 runs per prompt variant) or from blind data. Differences of a variant are
  judged on medians and spread, not one run.
- Decides ceiling and direction with written rules: when a direction is dropped, when a ceiling is
  accepted, how many blind accesses a claim may spend.
- Writes the next prompt from artifacts, without blinding hints about a mechanism learned from a
  blind result. After a closed-battery failure, reproduce the failure on open data or a constructed
  control first and make that control the task; pass only a per-class PASS/FAIL summary, not numbers
  or mechanisms from the closed zone. When a critic is assigned to a state, wait for its report and
  turn its findings into controls before launching the next executor on that line.

### Executor (lab assistant)

- Writes and rewrites one evolving file; no script zoo. Starts from artifacts (prompt, `RESULTS.md`,
  definitions), not a resumed session.
- Derives class definitions and characteristics from primary sources with citations.
- After each change: run the open battery and attempt to break the change itself (break-attempt)
  before accepting it.
- Honest refusal: a clean version that regresses is not adopted; it is recorded with its reasons
  while production stays unchanged (the v10 case).
- Keeps `RESULTS.md`: version table with measurements, rejected hypotheses with causes, ceilings
  with evidence, ordered next checks. This file is the only context channel between sessions.
- Runs only open tests. A battery used to score a claim is never given to the executor to run.
- Use one evolving executor per chosen direction; a parallel executor series is for comparing
  prompts/models or independent hypotheses. Every executor gets an external wall-clock limit that
  the orchestrator enforces (stop the thread/process at the deadline; a prompt budget alone does not
  stop a bb child thread).

### Critic (independent reviewer)

Separate read-only context that does not see the executor's reasoning. Looks for semantic defects
(what a rule really selects against what the class means), counterexamples, missing checks and
circular evidence, and audits the battery and the orchestrator's prompts too. Run on stable states,
not every iteration. Every critique item is checked by measurement; refuting an item is a normal
outcome.

### Verification battery (artifact, not a role)

Written by the orchestrator, evolves apart from the classifier:

- Validate every check on truth first; a truth mask that fails is a broken test or a marginal
  fabrication, and is resolved before use.
- Report INSUFFICIENT instead of a false pass when data is thin (<8 measurements).
- Negative controls: random or inverted masks must fail. An empty mask passes only when the object
  is absent.
- Put the instrument itself in question: a detrend sigma near the object radius removes the
  object's own relief and shows meddiff ≈ 0.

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

### Prompt to an executor

- Measurable target (numbers, checks), fixed regression bar, time budget and external timeout,
  hard reading order (last `RESULTS.md` sections, definitions, critique).
- First measurable prototype by about a quarter of the budget; note the elapsed time when the
  target is met.
- One evolving file; parameters in data units (sounding spacing, depth range), not export-window
  units.
- "While the criterion is unmet and budget remains, continue; do not stop with open defects."
- Record rejected variants with their causes so a later session does not retry them.
- Break-attempt after every change; blind maps for validation only.

### Two batteries and isolation

- **Open battery**: tests in the executor scratch, run freely and revised with the candidate. It is
  training signal, not verification.
- **Closed battery**: orchestrator-owned and fixed. The executor receives only a PASS/FAIL summary
  per class, no mechanism. Never put the scoring battery into the executor prompt to run.
- **Isolation**: the executor sandbox mounts a tmpfs over the experiment root and binds only the
  scratch directory and read-only training data; network is off or literature-only. Check from
  inside the sandbox before each run that a control file in the closed zone cannot be read.
- **Blind data**: staged maps live only in the closed zone. A small final set stays unseen even by
  the orchestrator until the end and is run once.
- **Journal**: blind-data accesses are written down (when, which map, what decision).
- **Results table**: the harness writes `results.tsv` per run; the agent's reasoning stays in
  `RESULTS.md` and is not the measurement record.

### Circular evidence

Patterns seen in the chart-region work; a new check is suspect if it falls into one:

1. The same source proposes and scores (DEPARE polygons gate a bank mask and score it).
2. The criterion cannot fail by construction (classifier draws a 2.5 h buffer, scorer requires 50 %
   within 3 h).
3. The same metric gates the classifier and scores it (edt width on both sides).
4. Partial circularity: a feature computed from the same surface (skeleton from z, channel as
   proximity to that skeleton).
5. Orchestrator leak: blind results put mechanism hints into the next prompt, or the same model
   owns both the class definition and the synthetic truth generated from it.

Remedy: attribution proposes, independent morphology disposes (two independent measurements agree);
synthetic truth is generated by a separate agent from the written class specification; closed
battery; blind-access budget and journal.

### Validation of the battery itself

Before a battery verdict counts for a change, run its **mutation set**: inject known defects into
the classifier and confirm every one is caught. Keep the mutation taxonomy next to the battery; extend
it when a missed defect appears. Negative controls and calibration checks are part of the same
self-test.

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
| region battery (`tools/verify_morph.py`, v1.2.1) | region classifier predictions on a TIN depth grid: channel flank contrast (axis deeper than BOTH flanks, section-centred), pit/bank ring closure on the detrended surface + boundary contrast; v1.2.1 registers nonzero TSV x0/y0 origins before wall-distance construction | `morph_report(z, pred, dx, label)`; `tools/run_battery.py --classifier <py> --tsv-dir <dir> [--jobs dev\|reserve\|all]` |
| region truth recall (`tools/score_region_truth.py`, closed) | synthetic scenes: per truth object detected or not, typed `closed`/`unclosed` from the truth grid; false-positive components; channel IoU/recall/precision and explicit no-channel false-positive cells/components. Catches deletion, which the morphology battery passes as EMPTY | `--classifier <py> --scene-dir DIR [--tsv-dir DIR] --scenes a,b`; `--selftest` first |
| run scorer (`scripts/research/score_run.py`, closed) | one executor run: morphology battery on real charts + truth recall on training big scenes, fresh big/bay instances, the channel reserve and no-channel negative controls; refuses a candidate naming closed paths; appends `battery.tsv` | `--scratch <run dir> --run-id ID` |
| battery mutation set (`tools/test_battery_mutations.py`) | every injected defect (negative control, class swap, boundary flood, speckle, displacement, one-sided deepening) must be caught; truth masks must PASS first | `python3 tools/test_battery_mutations.py` |
| closed-battery summary (`scripts/research/closed_battery_summary.py`) | strips chart names and mechanisms from a battery run; the only form an executor may receive | `python3 tools/run_battery.py ... \| python3 scripts/research/closed_battery_summary.py` |
| executor sandbox (`scripts/research/run_executor.sh`) | bwrap tmpfs over the experiment root, bind scratch + training data only, in-sandbox control check, harness-written `runs/results.tsv` | `scripts/research/run_executor.sh --prompt FILE --check-only`; without `--check-only` runs the model |
| OpenCode executor sandbox (`scripts/research/run_executor_opencode.sh`) | same whitelist isolation for OpenCode executors, with credentials confined to a per-run copy of a credential-only XDG profile and a process-group hard timeout; runs are a separate model family, not swe-* replicates | `scripts/research/run_executor_opencode.sh --prompt FILE --check-only`; without `--check-only` runs the model |

See the tool headers for details and [VIEWER.md](VIEWER.md) for visual inspection.
