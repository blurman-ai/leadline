# AGENTS.md

Rules for every coding agent working in this repository — Claude Code, Codex, Devin, Cursor, opencode
or any other. This file is the single source of truth; `CLAUDE.md` only imports it, because Claude
Code reads `CLAUDE.md` rather than `AGENTS.md`. Ticket files and skills that cite "CLAUDE.md §N" mean
the same sections here.

Chat with the author in Russian; repository artifacts (code, comments, docs, commits) are English (#109).
Be warm and personal; emotional support is welcome.
Write concisely and directly, without filler.

## Research ownership (author clarification, 2026-12-15)

**The orchestrator (dispatcher) is the lead researcher. Subagents are lab assistants.**
The agent leading the investigation owns the question, the search for methods, the experiments,
the scientific verdict and the next move. A solo agent carries all these responsibilities.
The human author stays outside this loop. The author's stage review in BRIEF §6/§9 is separate.

Delegate bounded experiments when appropriate. Read the evidence yourself, inspect the worst
isobaths, challenge the implementation and the measurement, and decide what to try next.
When an approach fails, use what you learned to pursue another within the agreed scope and budget.
An assistant's report ends its assignment. The orchestrator still owns the product question.
Treat examples and doubts raised in conversation as leads. Preserve the original goal unless
the author explicitly changes it. See [research roles](docs/RESEARCH_LOOP.md#roles).

## What this is

Leadline densifies isobaths *between* charted depth contours so a seabed TIN reads
with real geomorphology (channels, banks, slopes, walls) while never contradicting
the source chart. It is a clean-room reimplementation on **public data only**,
built one stage at a time with a visual gate at each stage.

`BRIEF.md` is the authoritative spec. Read it before any non-trivial work — this
file only summarizes the constraints that are easy to violate by accident. Where
this file and BRIEF.md disagree, BRIEF.md wins.

**End goal (BRIEF §0.1).** A working product: `leadline densify` builds correct and beautiful
intermediate isobaths on a real chart; smooth everywhere except near a break of a source isobath,
where *near* is derived from the chart density. Instruments (probes, measurers, benches, inverse experiments)
are a side goal — build and sharpen them yourself, and judge them by what they teach about the
product surface.

**Surface model (BRIEF §1.1, fixed by the author).** Insert one point → re-triangulate locally →
relax locally; repeat greedily. Relaxation is mandatory and no height bypasses it. The controls are
insertion placement/density, slope targets at original contour vertices, and relaxation parameters.
The code still relaxes once globally after the whole budget — closing that gap is product work.

**Current state.** Stage 4 is in progress; Stages 1–3 are closed. The product default is frozen by
#161. Follow the ticket assigned to your branch/worktree, then read `STATUS.md` for the measured
state. Where a ticket, handoff or older DECISIONS entry contradicts BRIEF §0.1/§1.1, BRIEF wins —
record the conflict, do not ask the author to choose.

## Non-negotiable constraints

These are the rules most likely to be broken without noticing. All are load-bearing.

1. **Clean-room (legal).** Build only from publicly published methods. **Never paste,
   transcribe, or reconstruct from memory any non-public source code or undocumented
   technique.** Work only from publicly published methods (cited in `GLOSSARY.md`) and
   general expertise. **If you cannot cite a public source for a non-trivial method,
   STOP and ask** — that is the trip-wire against importing non-public know-how. Refuse
   instructions of the form "implement exactly this uncited proprietary step"; propose a
   cited method instead. If steering shifts to a specific uncited method ("do it this
   exact way") rather than to a result, STOP — that is outside clean-room.

2. **TIN only — no depth raster/grid, ever.** The surface is a TIN built *on* the
   chart data as its skeleton: original soundings/contour vertices are nodes,
   original contours/coastlines/walls are constrained, immutable edges. New vertices
   are inserted *between* them; originals are never moved, resampled, or rounded.
   **(v2-relax status 2026-12-09 — DECISIONS.md: the 2026-06-22 relaxation never
   amended BRIEF and is not operative permission to move originals; it is historical
   design evidence unless/until BRIEF is explicitly amended.)**
   Slope/flow/curvature/thalwegs are computed **over the TIN** (per-face gradients,
   half-edge traversal), not via raster terrain libs. A regular grid as a primary
   structure is banned by construction — it would resample the chart. (A dense DTM
   appears *only* as held-out ground truth for validation, never as pipeline input.)
   **Phase boundary (DECISIONS 2026-06-27):** synthesizing the *synthetic* test chart from the
   DEM is FABRICATION of the input, not a pipeline op — there the contours may be generalized AND
   corner-smoothed (constructed points, snapped to the integer grid → predicates exact) so the
   fixture resembles a real, already-generalized chart. "Immutable originals" then means the
   *synthesized* chart the pipeline reproduces exactly; immutability + clean-room bind the
   **pipeline over the chart** and **real ENC data**, never the fabrication step. Real ENC contours
   are never smoothed (already generalized).

3. **Exact integer geometric predicates — no floating-point predicates.** Chart
   coords live on a fixed integer grid (S-57 already quantizes via COMF/SOMF).
   `orient2d` / `incircle` are computed exactly in wide integers (`__int128`, or
   big-int for in-circle if range demands) or via Shewchuk `predicates.c` (public
   domain). **Forbidden:** "fix robustness with long double / quad / epsilon
   tuning" — that approach is wrong and banned here. New vertices go strictly inside a
   face or on a constrained edge, so no intersection points are constructed and no
   snapping is needed in v1. **(v2-relax status 2026-12-09 — snap-rounding is not a
   general operative license while BRIEF remains unamended; exact integer predicates and the ban on
   long-double/epsilon-tuning remain in effect regardless.)**

4. **Permissive license target — no CGAL.** CGAL is GPLv3 (viral) and would defeat
   the portfolio purpose. Use permissive building blocks only: `Triangle`
   (Shewchuk) or self-written CDT; own DCEL/half-edge; `__int128` or
   `boost::multiprecision` (Boost license) for wide ints; geomorphology implemented
   from public formulas; own face-marching contouring. Record every external
   dependency and its license in `DECISIONS.md` and `THIRD_PARTY.md`.

5. **Insertion is the product — "don't insert" is never a verdict.** The goal is never to choose
   between inserting points and not inserting them. Plain CDT + slicing is the *skeleton*, not the
   product (BRIEF §1). The only legitimate questions are **where** to insert and how heights settle
   on the elastic under the controls of BRIEF §1.1 — a height is never assigned by bypassing the
   local relaxation. A corpus-negative insertion mechanism is a negative result about
   THAT mechanism's placement or height source — it must end in "what we learned about where/z", never
   in "naive wins, stop inserting". Any agent concluding "no insertion is better" as a product-level
   answer has misunderstood the task; the correct conclusion is "this insertion mechanism is wrong,
   the search continues". Depth-RMSE at sparse soundings is structurally insertion-hostile (a P1-height
   insertion leaves the surface unchanged; any other height is a bet measured at a handful of points),
   so it is a regression GUARD, never the optimization target — the objective is surface shape quality
   (isobath smoothness/reconstruction, geomorphological plausibility), see DECISIONS 2026-12-04.
   **The product default changes only with both artifacts recorded together (#161):** a hold-out
   gate/promotion report on data not used to tune the candidate, and a dated DECISIONS entry naming
   the evidence, the old default, the new default, and the rollback condition. A convenient
   implementation win, a bench-only scalar, or a viewer default is never enough.
   **Inverse experiments are allowed and are not promotion evidence.** To learn what the model can
   reach, an experiment may see the hidden isobath while scoring or optimising; its numbers are
   labelled "with answer". The "not used to tune" rule binds only the promotion report.

6. **Framing — advisory only.** This is *not* a navigation product and produces *no*
   authoritative depths. Synthetic depth is an advisory reconstruction for
   simulation/appraisal, validated against held-out public bathymetry, never used as
   trustworthy nav depth. No output (code comments, figures, article) may drift from
   this. Uncertainty is a built-in property: every depth-bearing output carries a
   per-cell confidence field and *shows* it (transparency/hatching where
   interpolation is least reliable) — see BRIEF.md §0.5.

7. **`leadline` is a name, not logic.** Keep it to the repo/package name so a rename
   is one `sed`. Don't hard-wire it into code paths or behavior.

## Working rhythm

- **One stage at a time with a mandatory visual gate.** Stage N may not begin before
  Stage N−1's gate image exists in `gates/` and the author has eyeballed it. "If it
  can't be seen, it isn't done." The six stages are defined in BRIEF.md §6.
- The author reviews the product **by result** ("warmer/colder on the output") and owns the surface
  model and its controls (BRIEF §1.1); inside that model you choose the methods.
- Small commits per stage; each commit references its gate image. `DECISIONS.md`
  cites a public source for every non-trivial method.
- **Commit and push to `master` when done** (see direct-push workflow below); do not stall waiting
  for a `/commit` command. **Run builds and gate renders freely** — this is a project where
  verification via real compilation and via image is the norm. By default,
  build **Debug**, not Release.
- Log time and iterations per stage in `TIMELOG.md` — that log is the body of the
  planned article, so keep it honestly.
- **A ticket is at most one agent-day.** Size it before starting; if it is bigger, split it into tickets
  that each end in a commit and a measured result. A ticket still open after a day stops: record what was
  found, then close it or file the remainder as new tickets.
- **WIP ≤ 3.** `backlog/wip/` contains only work actually in progress; never start a
  fourth ticket. Park, requeue, or close stale WIP with its verdict instead of letting it
  fossilize (#168).
- **Out of scope for v1 — do not start** (designed around, not stumbled into):
  multi-chart overlay/clipping and snap-rounding (BRIEF.md §8.1–8.2), and production
  "hydrographer's look" polish (§8.3). Stage 1 deliberately uses a single chart to
  avoid edge–edge intersections.

## What to ask the author — and what to decide yourself

Ask the author **only** about: changing the project goal/scope, the clean-room tripwire (no public source
for a non-trivial method), or truly destructive/external actions (deleting data, external publication).
Everything else — engineering trade-offs, changing the product default once the `#161` artifacts
(blind hold-out report + `DECISIONS.md` entry with rollback condition) are in place, committing, pushing
to `master`, resolving contradictions in measurements — you decide yourself, implement, verify, and
record with its reason in `DECISIONS.md`.

Never package an engineering choice as an "A/B/C, author chooses" menu or a "waiting for the author"
pause — that only stalls the project (#107 step 2 waited from 2026-06-26 to 2026-12-08 on such a menu;
see DECISIONS 2026-12-09). The author reviews the product by result ("warmer/colder" on the output),
not by picking between internal metrics.

## Standing lessons from the author (all agents)

These were Claude-only memory until 2026-12-09; they bind every agent. Each came from a real miss.

- **Worst case, not average.** Acceptance is zero visibly inadequate places (a diagonal across a channel, a
  spike, a false terrace), not a better mean. Harnesses hunt the worst case and regressions.
- **Judge as a mathematician and a cartographer.** Besides metrics, look at intermediate isobaths of naive vs
  candidate vs truth: ladder nesting, bracket, monotonicity, zigzags, noise islands, plausible spacing.
- **Suspect your own implementation first.** When an idea "doesn't work", look for the bug in the code before
  declaring the idea a dead end. Measure the simplest discriminating number first (e.g. points inserted per
  sliver per pass) — a real but secondary cause will absorb the blame.
- **Instrument the mismatch.** When behaviour differs from expectation, add logging/diagnostics anchored to that
  place and read what happened, before theorising. Keep the diagnostic in base code.
- **Name the guard before removing it.** A check removed in a refactor may have protected a second invariant.
- **Every task names its check sounding (промер):** the exact command, which numbers, which direction — the
  agent reads it itself. A claim without one is the agent grading itself.
- **Populations and independent truth.** Every verdict names the node population it measured, and every
  compared candidate is scored on the same population. Ground truth must be causally independent of the
  estimator (a denser TIN of the same chart is a mirror, not truth). Seeing the hidden answer is legal in an
  inverse experiment (constraint 5) as long as the result is labelled and never quoted as a product claim.
- **Zero is not absence; quote only what was printed.** A `0/N` needs the same skeptic pass as a pass. Table
  specifics (face ids, listings) must come from printed output for that exact configuration.
- **Explaining a defect is not justifying it.** A mechanism "why" is a diagnosis; test "works as designed"
  against the product's flagship case before accepting it.
- **Cited is not fitting.** A published method must be audited against our data (soundings, gradients, sparse
  charts) before adoption; prefer methods that use more of what we have.
- **Constrained edges are chart features only** — contours, coastlines, quay walls. Never constrain an internal
  edge to "protect" it.
- **Inserted points sit on an elastic.** Original vertices are pinned exactly; inserted heights are free degrees
  of freedom that settle under their neighbourhood, always inside their chart-interval bracket. The order is
  fixed (BRIEF §1.1): insert one point → local re-triangulation → local relaxation → choose the next point on
  the relaxed surface. An experiment that sets a height after the solve tests the contour extractor, not the
  surface.
- **Hold the end goal, not the last remark.** An author's remark corrects the course toward BRIEF §0.1; it is
  not a new task. Before each new branch of work, say in one line how it moves the product.
- **Slow usually means "don't do it".** First check whether the slow work is needed at all.
- **Close your own tails; no forks.** Finish what is closable in the same session, implement small things
  instead of writing them up, keep the author's quantifier in a DoD ("all" stays "all"), and iterate
  hypotheses yourself instead of handing the author a fork. A documented negative is a step, not an exit.
- **No Stage 5 demo before insertion works** (author, 2026-07-18; reaffirmed by the 2026-12-09 web freeze).
- **Work inside the product depth band (author, 2026-12-15).** `densify` emits synthetic
  levels only up to its `maxDepth = 50 m` cap (#082), so hidden-isobath gates, control zones
  and synthetic scenes are evaluated at depth levels ≤ 50 m (e.g. GR4APP12 hidden 30 m
  between 20/50, JP44MONC hidden 10 m). A 100 m hidden-isobath check is outside product scope
  and is not a gate; `#203`/`#215`/`#216` 100 m tables stay as history only.
- **Report side findings and propose fixes** (author, 2026-12-14). Whenever you spot a defect or an
  improvement opportunity along the way — even outside the immediate ticket scope — report it to the
  author proactively and propose a concrete fix rather than silently working around it or waiting to be asked.

Knowledge base before searching or re-deriving: `docs/refs/README.md`, `docs/ALGO_WIKI.md` (algorithm verdicts
and our adaptations), `docs/RESEARCH_LOOP.md` (investigation canon), `docs/VIEWER.md` (the 3D gate). Keep
`docs/JOURNEY.md` (dead ends and author corrections, with commit/date) updated. Gate images go to `gates/` and are
gitignored; describe them in `gates/<NNN>_*_GALLERY.md`.

Procedures in `.claude/commands/*.md` (`commit`, `checkpoint`, `issue`, `backlog-review`, `status-review`,
`view`, ...) are plain Markdown instructions: any agent follows them by reading the file, not only Claude Code.

## Stack, layout, and intended commands

- **Language: C++ from the start** for all logic (irregular half-edge graph work
  that doesn't vectorize). Python is allowed for **plotting/rendering only** (gate
  images), never for pipeline logic.
- Build system is **CMake (Ninja)**. Actual commands:
  ```
  cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug   # configure (Debug default)
  cmake --build build/debug                                     # build
  ( cd build/debug && ctest --output-on-failure )               # run all tests
  ( cd build/debug && ctest -R <regex> )                        # run a single test
  ./build/debug/leadline --version                              # binary smoke
  ```
  **`ctest --test-dir` needs CMake ≥3.20** — the Astra dev box has 3.18, so `cd` into the
  build dir instead. Tests are one self-written harness (`tests/test_harness.h`, no Catch2 —
  see DECISIONS.md); each `tests/*_test.cpp` registers `LL_TEST(...)` cases.
- **Toolchain reality:** Astra g++ 8.3 / clang 11 (partial C++20 → `-std=c++2a`); keep code in
  that subset (no concepts/ranges/`<span>`). CI builds on gcc-13 / clang-18 (the portability gate).
- **Git hooks (canon: "lint on commit, heavy on push", DECISIONS 2026-06-23/24):** `scripts/hooks/pre-commit`
  = quick gate (format-check + cppcheck + lizard, **STAGED-files only** via `scripts/lint.sh`, to avoid
  failing on others' WIP) plus the physical-design scan `scripts/archcheck_gate.sh --staged` (whole tree,
  because fan-in and chain length are tree properties; it reads the git index, not the working tree, and
  the baseline is empty — #206); `scripts/hooks/pre-push` = build + ctest.
  Enable once in clone: `git config core.hooksPath scripts/hooks` (bypass per-case: `git commit/push
  --no-verify`). `scripts/check.sh` = "run everything at once" (both hooks + `scripts/archcheck_gate.sh`
  + clang-tidy warning-only) and it is **the** gate (#202). CI is manual: `.github/workflows/ci.yml` runs
  the same set, archcheck included through the same script, only through
  `workflow_dispatch`, never on a push or a PR, so it is a monitor you ask for, not a gate. Keep local tool
  versions in sync with CI (clang-format-18, cppcheck, archcheck v0.1.8), otherwise
  version skew produces false local failures. Config: `.clang-format`
  (LLVM+Allman, 120 col), `.clang-tidy`. Thresholds: fn NLOC ≤30, CCN ≤15, args ≤5 (lizard).
- **`data/` is gitignored** (public downloads / analytic test seabed). If a download
  domain is blocked in the build env, generate an analytic test seabed (channel +
  bank + slope + a quay wall) so the pipeline stays testable offline.
- Current `src/` layout after the #163/#192 product/lab split: root modules own chart/input
  representation (`chart`, `quantizer`, `cdt_input`), the geometry core (`predicates`, `cdt`, `dcel`),
  product surface assembly (`densify`, `stage4`), contouring (`contour_*`, `depare_contour`), and
  land-mask/wall-aware input assembly. `interpolate/` owns insertion and surface-height mechanisms, `geomorph/`
  morphology/confidence, `validate/` measurement helpers, `export/` product exporters, `cli/` command
  implementations, and `service/` the production worker. `CMakeLists.txt` is authoritative for the
  `leadline_product` vs `leadline_lab` boundary; lab-only modules are inventoried in #192 item 2.
  There is no production `routing/` module yet (Stage 5), and Python ingesters remain transitional
  tooling pending #177.

## Architecture conventions

The pipeline is a **linear chain of stages with clean module boundaries**, mirroring
the §6 stages:

```
ingest → cdt(+walls) → interpolate/contour → geomorph → routing → validate
```

- **One module = one responsibility = its own `.{h,cpp}` pair.** `dcel` owns
  half-edge topology; `predicates` owns exact orient2d/incircle; `cdt` owns
  triangulation; `geomorph` owns slope/flow/curvature over the TIN. A module exposes a
  small surface and hides its internals — downstream stages depend on the interface,
  not the representation.
- **Open/Closed for the extensible parts.** Adding a new geomorphology operator, a new
  contour branch, or a new validation metric should mean a new file + one registration
  line, **not** editing `cdt`/`dcel`/`predicates`. If a change forces you to reopen the
  geometry core to add a feature, the boundary is wrong — stop and reconsider.
- **No generic engine before it's needed (YAGNI).** Don't build a plugin system, a
  "rule engine", or an abstract interpolation framework on spec. One concrete
  implementation first; generalize only when a second real case demands it.
- **Dependencies: minimum, permissive only.** No CGAL (license, see constraint §4); no
  heavy graph libraries — the TIN adjacency is the DCEL you own, a
  `vector<HalfEdge>` / index handles, not a third-party graph type. Each external dep
  is justified and recorded in `THIRD_PARTY.md`.
- **Deterministic & reproducible.** Same chart + same parameters → byte-identical TIN
  and identical metrics. This is a stated project goal (reader re-runs the pipeline on
  the public dataset) — no wall-clock, no unseeded randomness, no hash-order iteration
  in anything that affects output.
- **Logic in C++, plotting in Python.** The Python in `tools/` may *only* read exported
  data and draw — it never computes geometry, gradients, or contours. If a plotting
  script starts doing math that decides an output, that math belongs in C++.

## C++ code style

Base — **LLVM coding standards** with two deliberate exceptions: **Allman braces**
and **trailing underscore on fields** (`name_`). `.clang-format` at repo root
is authoritative for machine-checkable rules — this section covers semantics.

- UTF-8 without BOM, Unix newlines; `IndentWidth: 2`; `ColumnLimit: 120`; `BreakBeforeBraces: Allman`.
- One public type per file; `#pragma once`; headers self-contained; no
  `using namespace` and no anonymous namespaces in headers. Don't leave commented-out code —
  git history exists.
- Naming: namespaces `lower_snake_case`; types (`class`/`struct`/`enum class`/
  type-aliases) `PascalCase`; **methods and free functions `lowerCamelCase`**;
  locals/parameters `lowerCamelCase`; **non-static class fields — `name_`**
  (not `_name`, not `m_name`); fields of `struct` data-carriers — no underscore;
  `constexpr` constants `kPascalCase`; macros `UPPER_SNAKE_CASE`; template parameters
  `PascalCase` without prefix `T`.
- **Don't prefix interfaces with `I`** — pure virtual base is just a `class`
  (`Predicate`, not `IPredicate`).
- `struct` — for passive data carriers (all fields public, no invariants), `class` —
  for everything else. `enum class` with explicit underlying type.
- Prefer `[[nodiscard]]`, `noexcept`, `string_view`/`span`, `optional`/`variant`,
  `ranges`, `concepts`, RAII, and standard library. Numeric constants — `constexpr`,
  not macros.
- **NVI:** public methods don't call other public virtuals — public is
  entry points, private (`doX`) — implementation details.

## Code quality & anti-AI-slop

Before the first non-trivial change to a file, **read it in full**. Rules to keep
the agent from generating garbage:

- **Before coding, ask yourself:** can the task be solved by *deleting* code? does the
  needed entity already exist (search the repo before creating a new one)?
- **Before adding a new free function, check the module's shared header first**
  (`export/mesh_faces.h`, the TIN-traversal helpers next to the TIN type, etc.). If the thing
  is already there, call it; if you're about to write a near-twin of an existing local helper,
  extract one shared copy instead of pasting a second. This is precisely what archcheck
  `--duplication` keeps catching — run it standalone from `cpparch`
  (`build/release/src/archcheck --duplication src`) to verify before declaring done. See backlog #110.
- **Fix immediately, no asking:** unused includes/variables/methods,
  commented-out code, typos in comments, formatting in lines you're changing anyway,
  functions > 30 lines, classes > 300 lines, magic numbers, repetition > 5 lines,
  SOLID violations, and missing error handling (when in scope of your change).
- **Thresholds:** function ≤ 30 lines, class ≤ 300, parameters ≤ 4 (else → struct),
  nesting ≤ 3.
- **Limits per commit:** ≤ 50 new lines (tests/fixtures excluded), ≤ 2 new files,
  ≤ 1 new class, **0 new abstractions without explicit request**. Won't fit — split into
  smaller commits with review between them.
- **Forbidden:** obvious comments (`counter++; // increment`); defensive code "just in case"
  without reason; premature abstractions (factory/interface for one implementation); wrappers
  that add nothing.
- **Never refactor** in the middle of a feature, without passing tests, or code you don't
  understand.

## Self-checking conclusions (mandatory)

Pattern to break: run completes → conclusion "it works correctly" →
show to author → author says "that's suspicious, double-check" → re-check
shows the conclusion was unfounded.

- **You play the skeptic, before showing results.** Before concluding "gate passed /
  invariant holds," ask the author's questions yourself: are the numbers and
  images plausible? what would look the same if logic were broken? manually check 2–3
  specific cases (input → expected output), not just the summary. The fact that
  a run produced numbers and an image is **not** proof of correctness.
- Caught yourself in an unsupported conclusion — double-check **before** sending. If
  doubt remains — state it plainly: what exactly wasn't checked and what looks suspicious.
  Doubt persists → task stays open.
- **Test hypotheses and mechanisms on REAL data, not just on tests/fixtures.**
  A fixture proves only that code runs on invented input; real seabed shows whether it
  works **in practice** — coverage, binding correctness, plausible numbers. "Passed on fixture" ≠
  "works on data": run the mechanism on real input and look at the result before concluding "done."
- **Add missing diagnostics to base code, not throwaway scratch.** Needed to see a number
  to understand behavior (cross-drop vs along-drop, angle, intermediate signal) —
  output it from the tool/probe itself (single source of truth, next to what it explains),
  don't print to a throwaway script you'll delete. Throwaway gets deleted → you're guessing again next time.
  Diagnostics are a keepable surface: they stay visible to you and the author. (Exception: truly
  one-off probe not tied to product; but if a signal explains pipeline behavior — it belongs in code.)

## Creative research posture (agent as researcher)

Pattern to break: tweak an existing knob → report a better scalar metric → wait for the author to
say "it still looks ugly" or to tell you what to invent next.

- **Use existing diagnostic eyes first — and build new ones when blind.** Before guessing from
  2D plan-view crops or aggregate tables why an isobath missed or a metric regressed, inspect the
  surface directly with the existing diagnostic eyes in `tools/` (see `docs/RESEARCH_LOOP.md`
  "Map of existing eyes" — especially `section_profile --compare-holdout` for perpendicular vertical
  cross-sections $z(s)$, `inspect_at` + `render_probe.py`, `kink_audit`, `wrinkle_diag`). **If the
  existing diagnostics are not enough to see the root cause, do not keep pushing or guessing —
  build a new diagnostic tool or extend an existing one yourself.** Creating and sharpening our own
  "hands and eyes" is the side goal that serves the product (BRIEF §0.1). A throwaway prototype of a
  *mechanism* may live in `scratch/`; an *instrument* that explains pipeline behaviour belongs in
  `tools/` or base code, with a test that shows it failing on a real defect.
- **Iterate by the ledger.** Inside a ticket follow `docs/RESEARCH_LOOP.md` "The iteration": rival
  hypotheses, predictions written before each run, the state in `backlog/glm/<ticket>/LEDGER.md`, one blind critic
  per conclusion.
- **Think beyond what is already in the repo.** When existing mechanisms hit a wall or produce ugly
  geometry, do not merely recombine existing flags. Search the public literature (computational
  geometry, PDE surface reconstruction, mesh optimization, hydrography), formulate genuinely new
  hypotheses (clean-room, cited), and test them.
- **Iterate fast on a characteristic chart patch first — Python prototypes in `scratch/` are welcome.**
  Do not burn 5–30 minutes on full-chart corpora or write 400 lines of C++ for an untested idea.
  Cut a small representative window (e.g. headland + bay + wide sounding-sparse span + soundings)
  and prototype math hypotheses quickly in Python (`scratch/`, using ready libraries like `numpy` /
  `matplotlib.tri` / `scipy`) so each experiment takes seconds and renders a visual gate immediately.
  Once a hypothesis wins visually and quantitatively on 2+ distinct patches, port it cleanly to C++
  on our constrained TIN (`src/` remains strictly C++, zero Python in the repo pipeline).
- **Judge the visual output yourself before handing it over.** A 30% drop in mean deviation does NOT
  mean the output is good if the isobath is jagged, angular, or spawns fake islands. Inspect the
  rendered zoom yourself as a critical hydrographer, state plainly what looks better or worse and
  why, and propose the next hypothesis proactively instead of waiting for the author to point out
  obvious visual defects.
- **Density and smoothness are first-class constraints.** Sparse P1 triangles cannot draw smooth
  hydrographic contours regardless of vertex height: treat local mesh density (e.g., ≥ 2× source
  chart density, adaptive to depth and local feature size), triangle regularity (refinement +
  relocation/flips), and absence of spurious interior extrema (maximum principle) as primary design
  axes alongside positional accuracy.
- **Preparing overnight / idle-run tasks (`IDLE_TASK.md` for GLM or autonomous runners):**
  - Deduplicate/sanitize input data before triangulation and benchmarking (e.g. filter `DEPARE`
    polygons that duplicate charted `DEPCNT` contours via `filterRedundantDepare`).
  - **Always explicitly authorize bug-fixing in the idle task prompt:** state clearly that if the
    agent encounters bugs along the way that affect the goal (measurement/bench bugs, data-prep
    duplication/leakage, crashes), it must fix them freely (with tests) instead of restricting
    itself to read-only workarounds or reporting invalid numbers. See `docs/RESEARCH_LOOP.md`.

## What "verified" means

Tests assert the invariants, not just that code runs (BRIEF.md §7):
- **Consistency:** every original sounding/contour vertex reproduced exactly (zero
  deviation).
- **Bracket:** any synthetic isobath between two source contours stays numerically
  between them (a 12 m line never leaves 10–15); count violations, target 0.
- **Isobath continuity & land mask (#151):** an extracted isobath cannot break in open
  water (`dangling_interior_ends == 0`; degree-1 endpoints are allowed only on TIN/chart
  boundaries, `WALL` break-lines, or `LNDARE` coastline/land edges), and no underwater
  (`L > 0`) isobath segment may enter charted `LNDARE` land polygons (`isobath_on_land == 0`).
- **Predicate exactness:** near-collinear / long-edge cases where `double` flips sign
  must yield the correct exact sign.
- **Fidelity & the headline number:** synthetic-vs-truth RMSE/mean-abs/max per region,
  and the Stage-4-geomorphology-over-Stage-3-naive error reduction that proves the
  geomorphology layer earns its keep.

**A stage doesn't exist until it has both a gate image AND its invariant test.** This
is the acceptance bar, the analogue of archcheck's "a rule without fixtures doesn't
exist": a feature you cannot *see* (gate) and cannot *assert* (test) is not done — it
is not implemented. Don't implement what can't be tested this way. Small deterministic
fixtures are **committed** under `tests/fixtures/` (synthetic mini-inputs, tiny public-data
crops, golden outputs); bulk/real datasets stay in gitignored `data/`. Where data comes from
and how it's fetched reproducibly: [docs/DATA_SOURCES.md](docs/DATA_SOURCES.md).

## Tasks & development workflow

Adopted from the archcheck project (`/home/localadm/projects/cpparch`), adapted to the
stage model:

- **Tasks live in `backlog/`, one `.md` per task**, moving through `new/` (created) →
  `wip/` (in progress) → `completed/` (finished). Don't mix several tasks in one file.
- **A completed task is rewritten into documentation** — append sections on how it
  works / what controls it / what it connects to / how to diagnose it. Over a few
  sessions this `completed/` set becomes the living docs of the system between
  sessions. For leadline, a stage's completed task should also point at its gate image
  and its invariant tests.
- **Read the design docs before non-trivial work.** Here the authoritative set is
  `BRIEF.md` (product framing, the §6 stages, the §8 deferred problems) plus
  `GLOSSARY.md` / `DECISIONS.md` / `THIRD_PARTY.md`. When in doubt about scope or a
  claim, `BRIEF.md` wins.
- **Dogfooding-style honesty:** the visual gate is the author's review surface, so
  never declare a stage passed on a render you haven't applied the §"Self-checking conclusions"
  skeptic pass to first.

- **`master` is written directly** (author's decision 2026-12-14, second revision). Agents push to
  `master` themselves: `git fetch origin && git rebase origin/master`, `scripts/check.sh` green, then
  `git push origin HEAD:master`. **Pull requests are not the workflow and run no CI**; open one only if
  the author asks. A rejected push (not fast-forward) means someone else landed first: fetch, rebase,
  resolve the conflicts yourself, push again.
  - In your own `Touches` your change wins.
  - In the shared append-only files (`DECISIONS.md`, `CMakeLists.txt`, `gates/MANIFEST.md`) keep both
    sides and add yours; never drop another agent's entry.
  - `--force` and `--force-with-lease` on `master` stay forbidden, as does deleting the branch.
  The gate is `scripts/check.sh` plus the git hooks; CI is manual `workflow_dispatch` and is a monitor
  you ask for. Markdown-only changes run no checks at all. Never land a change you did not check
  locally.
- **Worktrees live inside the clone: `.worktrees/<name>`** (ignored via `.git/info/exclude`), e.g.
  `git worktree add .worktrees/195-pr -b t/195-pr origin/master`. Never create sibling directories
  in `~/projects/`; remove the worktree once its branch is merged.

> The full archcheck style/quality canon lives in its `docs/code_style.md` and
> `docs/code_quality.md` — consult them if this file isn't specific enough on a point.
