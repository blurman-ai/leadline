# RESEARCH_LOOP — how an upscale algorithm gets investigated, tuned, and judged

Canon adopted 2026-07-17 (author steer: "настройка процесса — исследовать алгоритмы
геоморфологического апскейла через промер/глаз/микроскоп, тюнить параметры до оптимальных метрик
по гладкости и по идентичности геоморфологическим категориям"). One page: the loop, the population
rule, the model roles, the handoff rule, and the map of existing eyes.

## Why this exists

Three same-week investigations produced "contradicting" verdicts about the same estimators —
*geo loses to naive* (#123 field mean), *only ct is worth keeping* (profile eye, pit flank),
*mls wins 23/25* (#125 worst-per-cell) — because each measured a DIFFERENT node population.
None was wrong; the claims were population-scoped and quoted unscoped. The loop below makes the
scope explicit and the comparison uniform. The orchestrator weighs the scores alongside the
worst rendered sites when deciding which candidate to pursue.

**What the loop serves (BRIEF §0.1/§1.1).** The end goal is the product: correct and beautiful
isobaths. The loop researches which settings of the fixed surface model (insert one point → local
re-triangulation → local relaxation) give them on which relief. Instruments built along the way are
a side goal, kept and sharpened only for what they teach about the product surface.

## The loop (one algorithm or parameter change per pass)

The loop is the life of a mechanism across tickets; inside one ticket, work by **The iteration** below.

```
0 CANDIDATE   literature digest in docs/refs → ALGO_WIKI verdict BEFORE code
              (cited-is-not-fitting checklist: which of OUR data does the method use/ignore
              — soundings, gradients, contours; falsify on the worst case, not the easy one)
1 SPEC        backlog task (at most one agent-day): mechanism, glossary, промер, DoD quantifier,
              kill criteria, ladder
2 LAB         a change of a §1.1 control, behind an opt-in flag on the product surface code;
              the product default is NOT touched (#161); /view visibility via its own probe
              layer surface/<name> (docs/VIEWER.md pattern) — never via z_geomorph.
              Inverse runs (the hidden isobath visible while scoring) are legal here to learn
              what the model can reach; label them "with answer"
3 LADDER      a) point_lab --at on known-hard points (WHY traces: coh/ring/h/wants)
              b) case1_profile cuts across the features (curve shape, normals, INS bracket)
              c) geo_scoreboard v2: per-category mean+worst+smoothness       ← #131
              d) worst_cell 5x5 (spatial completeness — no region silently skipped)
              e) real charts: case1_cv (+ upscale_lab --real)
              Each rung gates the next. A failure → read WHY from the traces → next hypothesis
              (no forks to the author; a recorded negative is a step, not an exit).
4 TUNE        parameter grid sweep → scoreboard per set → verdict by worst-case-not-average
5 ACCEPT      adversarial acceptance of any WIN verdict and any weaker-model commit
              (the #122 pilot: 4 real defects passed 347 green tests, 0 passed acceptance)
6 AUTHOR GATE /view scene at milestones (product taste — not a per-step blocker)
7 RECORD      ALGO_WIKI verdict update (+ the промер that drove it), JOURNEY entry,
              task → completed
```

**THE RESEARCHER POSTURE (added 2026-12-06).** Do not stay trapped inside the repo's existing
mechanisms when the output looks bad:
- Search public literature for fresh, clean-room methods (e.g. PDE / maximum-principle surfaces,
  mesh sizing fields + ODT/Lloyd optimization, AMLE / intrinsic Delaunay Laplacians).
- Prototype and iterate on a **small characteristic real-chart patch** (seconds per run, not
  minutes) before touching full-chart corpora. Quick throwaway **Python prototypes in `scratch/`**
  using ready scientific libraries (`numpy`, `matplotlib.tri`, `scipy`, etc.) are explicitly
  encouraged during exploration to test PDE/geometry hypotheses fast and eyeball the result; only
  the winning method gets ported cleanly to C++ inside the repo.
- Inspect the rendered zoom yourself and be your own harshest visual critic: if mean deviation
  drops 30% but the contour is still jagged or spawns fake islands, call it ugly yourself, diagnose
  the geometric cause, and propose the next experiment proactively.

**THE MEASURER RULE.** A measurer is under test like any mechanism: the same line in reverse order
scores the same, an empty sample is a FAIL (never a PASS), and every compared candidate is scored on
the same frozen sample. A measurer bug found along the way is fixed with a test before any number from
it is quoted. A smoothness measurer excuses a break only near a break of a source isobath, with *near*
derived from the chart density (BRIEF §0.1) — never a hand-picked constant.

**THE POPULATION RULE.** Every estimator claim names the node population it was measured on:
whole grid / worst-per-cell / a scoreboard category / at-soundings CV. Verdicts from different
populations do not contradict each other and must not be merged into one sentence without the
scope. (mls and ct win on *disjoint* populations — measured 2026-07-17.)

## The iteration (inside one ticket)

How one ticket turns observations into hypotheses, tests and new hypotheses without burning tokens.
The method is strong inference — rival hypotheses and a test that excludes some of them, repeated
(Platt, J. R. (1964), *Strong inference*, Science 146(3642):347–353). The research state lives in a
file, not in a chat: `backlog/glm/<ticket>/LEDGER.md` (template below).

1. **Observe.** Read the ledger first. New questions come from three places: predictions that
   failed, the measurer's worst-place list, and two ledger rows that cannot both be true. Before
   forming a hypothesis, find one observation that is not already in a summary by querying the raw
   output. Check words like "identical" against every field.
2. **Hypothesize.** At least two rival hypotheses per question. Until the measurer has passed its own
   checks (the measurer rule), one rival is always "the measurer or the sample is wrong".
3. **Design.** Choose the cheapest contrast that separates the rivals. **Before running**, write into the
   ledger what each rival predicts, the frozen sample, the промер command and the decision rule. If no
   outcome would change what you do next, do not run it — redesign. Keep a fresh site or chart for
   confirmation; never confirm on the case used to choose the explanation.
4. **Run by script.** One control changed at a time, or a planned sweep: one command, one table. Keep the
   raw output and the replay command. Check the summary against raw observations at the worst sites.
5. **Judge.** Compare with the written predictions, inconvenient cases included. Each rival is refuted,
   survives, or is inconclusive (say why). New hypotheses become new ledger rows.
6. **Stop the ticket's experiments** when its question is answered, its day budget is spent, or a
   named missing observation blocks progress. Record which and rank what stays open. The orchestrator
   relates the finding to the product goal and pursues the next experiment within the active
   assignment, budget and WIP limit.

**One blind critic per conclusion.** A conclusion that goes into DECISIONS or ALGO_WIKI, or closes a
ticket, gets one critic pass in a fresh context: the question, the raw data and the replay commands
first, without the answer; its independent finding is recorded, then it sees the claim and tries to
overturn it. A solo agent without a second context marks its review "self-review". One critic call,
not a team.

**Session economy.** Each iteration may be a short fresh session that reads the ledger. No long-running
orchestrator carrying the whole history; no polling of a delegated agent — wait once with a long
timeout. Sweeps cost compute, not tokens.

Ledger template (`backlog/glm/<ticket>/LEDGER.md`):

```markdown
# LEDGER — #NNN <the ticket's question>

Goal (from the ticket): …
Frozen sample: <chart, level, site, sample hash>   Measurer: <tool @ commit>
Budget: one agent-day, started <date time>

## H1 — <hypothesis>
- Rivals: H1a …; H1b — measurer or sample artifact
- Predictions (written <time>, before the run): H1 → …; H1a → …; H1b → …
- Test: <cheapest discriminating contrast>. Decision rule: …
- Промер: `<command>` → raw: <path>
- Result: <numbers as printed>
- Verdict: refuted | survives | inconclusive — because …
- Spawned: H4, H5
- Critic: none | blind pass — reproduced | narrowed | failed

## Open questions, ranked by the decision they affect
1. …
```

## Roles

The assignment determines the role regardless of model. The human author stays outside the
research loop. The product review at a stage boundary remains governed by BRIEF §6/§9.

**Orchestrator (dispatcher, lead researcher).** Own the investigation from the product question
through the verdict. Form rival hypotheses, seek methods in public sources, design experiments
and build or commission the instruments you need. Inspect the raw evidence and worst isobaths
yourself. Resolve contradictory results, challenge the current approach and decide what to try
next. Record the evidence, the decision and how it changes the search. A solo agent also does
the lab work.

**Subagents (lab assistants).** Investigate bounded questions, implement prototypes, run experiments
and return reproducible evidence, surprises and counterexamples. They can challenge a premise or
suggest a new direction. The orchestrator verifies the findings and makes the research decision.
Before accepting a weaker model's work, the stronger reviewer independently challenges its
findings against the underlying evidence. Keep the blind critic's context independent.

**Handoff.** For a bounded lab task give the check sounding, the full acceptance criterion,
the rejection criteria and a plain-language glossary. For an open investigation give the product
goal, constraints, evidence required and budget. Leave the choice of methods and follow-up
experiments to the agent leading it. Keep observations, proposed explanations and explicit
author requirements distinct in briefs and memory.

**Idle-run / overnight task preparation rules (added 2026-12-07):**
- **Clean input data before triangulation & benchmarking:** filter duplicated or leaking chart
  data up front (e.g. `DEPARE` polygons whose `[zmin, zmax]` merely duplicate existing `DEPCNT`
  isobaths via `filterRedundantDepare`, and `holdOutLevel` widening any remaining `DEPARE` bounds
  so a holdout bench can never peek at the hidden isobath). This binds blind benches and promotion
  reports; an inverse experiment sees the hidden isobath on purpose and says so.
- **Explicit bug-fixing autonomy in `IDLE_TASK.md`:** every idle-run task prompt MUST explicitly
  instruct the agent that **if it discovers bugs along the way that affect the goal (measurement
  bugs, data-preparation bugs, leakage, crashes, broken scripts), it is free and expected to fix
  them directly (with tests and a short note in the report) rather than restricting itself to
  read-only mode or producing invalid numbers.**
- **Concrete, visual, non-slop reporting:** require concrete reach-level examples (coordinates,
  before/after numbers, visual zoom crops) answering the user's actual questions directly — never
  walls of aggregate tables over an unverified or leaked run.

## Map of existing eyes (what measures what)

**Eyes-first rule:** whenever a 2D isobath diverges from truth or a metric regresses, **inspect the
surface with existing eyes first** (especially a 1D vertical cross-section via `section_profile`
alongside the 2D crop) instead of guessing from plan-view or scalar tables. **If existing eyes do
not expose the root cause, stop guessing and build a new diagnostic tool or extend an existing one
yourself.**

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

Details and trust caveats: memory `case1-eyes-how-to-use`; per-tool headers are authoritative.
