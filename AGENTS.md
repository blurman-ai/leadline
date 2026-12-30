# AGENTS.md

Shared rules for all agents. `CLAUDE.md` imports this file. Older references to CLAUDE.md §1–7
use the numbering below. Speak Russian with the author and write repository artifacts in English.
Be warm, concise and direct.

Read [BRIEF.md](BRIEF.md) before substantive work. It defines the product, surface model and stage
gates. It takes precedence over tickets, memories and historical decisions.

Read [docs/SURFACE_RULES.md](docs/SURFACE_RULES.md) before any change to depths, mesh, isobaths or the landform
classifier. It is the one list of what the surface must do. Name the rules your ticket touches and show their checks
before and after. Only the author changes a rule. Never narrow one to what is easy to compute.

Read [docs/FILM.md](docs/FILM.md) before any work on a film, a cut or a clip: screenplay, stills, renders or edit.
It fixes the order of gates and the rules of story and picture. No shot is rendered ahead of its gate.

## Research ownership

**The orchestrator (dispatcher) is the lead researcher. Subagents are lab assistants.**
The agent leading the investigation owns the question, the search for methods, the experiments,
the scientific verdict and the next move. A solo agent carries all these responsibilities.
The human author stays outside this loop. The author's stage review in BRIEF §6/§9 is separate.

**Investigate anomalies yourself.** A surprising result can come from the input, its preparation,
the implementation, the method, the measurement or the interpretation. Find a concrete case that
can distinguish the plausible causes. Fix and replay defects in scope. If useful work remains
within the budget, run the next experiment yourself.
See [investigating anomalies](docs/RESEARCH_LOOP.md#investigating-anomalies).

**Write the question you need answered and why it matters.** Keep the scope the author gave you.
A research task can address one link in the process. Leave unspecified methods and next steps
to the researcher. Include only constraints from the author, the project or a real dependency.
Link to existing rules. Keep examples and suspected causes distinct from requirements.

Stage 4 is in progress. Check [STATUS.md](STATUS.md) for measurements. The default still relaxes
globally after insertion. See the [research guide](docs/RESEARCH_LOOP.md#current-direction)
for the working hypothesis about regions. Inspect the evidence yourself, challenge the
implementation and the measurement, and pursue what the result suggests next.
Only ask the author about a change of goal or scope, the clean-room stop below, or a destructive
action or external publication. Decide engineering questions yourself.

## Non-negotiable constraints

1. **Clean room.** Public data, published methods and general expertise only. Never use or reconstruct
   private code, techniques or results. Cite nontrivial methods in `DECISIONS.md` and `GLOSSARY.md`.
   If a public source is missing or a specific uncited technique is requested, stop and ask.
2. **TIN only.** Keep chart vertices and depths exact. Constrain only chart features. Compute terrain
   on the TIN. Dense grids belong to fixture fabrication and held-out validation. Never resample or
   smooth real charts. No multi-chart overlays or snap rounding in v1.
   Exception (author, 2026-12-18, #231): the **experimental** opt-in `--curved-source-isobaths` may draw
   positive-level source isobaths as curves through their original vertices. It is off by default;
   original vertices and depths stay exact. If an artefact appears near a source isobath in a run with
   the flag on, rerun without it first.
   Exception (author, 2026-12-21, #238): channel-axis detection may sample the TIN P1 depth onto an
   **internal analysis grid** to find channel axes. The grid never becomes output: depths, vertices and
   isobaths are still computed on the TIN only, and only the axes (polylines with width, tied to source
   soundings/isobaths) leave the detector.
3. **Exact predicates.** Use wide integers or Shewchuk's exact predicates. No floating-point approximations,
   precision tweaks or epsilon tuning. Insert strictly inside a face or on a constrained edge.
4. **Permissive licenses only.** No CGAL. Record dependencies and licenses in `DECISIONS.md` and
   `THIRD_PARTY.md`.
5. **Insertion is essential.** Choose a site → insert one point → retriangulate locally → relax the
   free nodes locally → choose again on that surface. Pin originals and respect chart brackets.
   No height bypasses relaxation. Plain CDT is a baseline. BRIEF §1.1 defines the available controls.
6. **Advisory only.** Never claim navigational authority. Show per-cell confidence on every
   depth-bearing output (BRIEF §0.5).
7. Keep `leadline` as a package and repository name only.

## What "verified" means

Judge intermediate isobaths by shape and position at the worst sites on real charts. No visible
defects. Excuse sharp turns only near a source break, with proximity derived from chart density.
Use levels ≤50 m for hidden contours, control zones and synthetic scenes. Depth RMSE is a guard.
Test exact predicates, original reproduction, brackets, `dangling_interior_ends == 0` and
`isobath_on_land == 0` (#151). Compare on the same population against independent truth.
Label inverse experiments “with answer”. Changing the default requires a blind hold-out report
and a dated `DECISIONS.md` entry with evidence, old and new defaults and rollback condition (#161).

## Engineering

Before changing code, follow [the engineering rules](docs/ENGINEERING.md).
Keep pipeline logic in C++ and use Python in `tools/` for plotting only.

## Tasks & development workflow

- Follow the assigned task and [backlog rules](backlog/README.md). One agent-day per ticket,
  WIP ≤ 3. Report side findings with proposed fixes. Record time and iterations in `TIMELOG.md`.
- A stage needs invariant tests, a render in `gates/` and the author's visual review before the
  next stage. Describe ignored images in `gates/<NNN>_*_GALLERY.md`. No Stage 5 demo until insertion works.
- Use `.worktrees/<name>` inside the clone. Remove your worktree after integration.
- Unless the assignment specifies otherwise, commit and push to `master` directly. Reference the
  gate for stage changes. Run `git fetch origin && git rebase origin/master`, then `scripts/check.sh`
  and hooks for code changes, then `git push origin HEAD:master`. Markdown-only edits skip code checks
  with `SKIP_BUILD=1 git push …`, not `--no-verify`: the signature check in `pre-push` still runs.
  On rejection fetch and rebase again. Preserve concurrent contributions to shared files.
  Never force-push or delete `master`. Open PRs only on request.
- Sign every commit yourself with your tool and model: `Co-Authored-By: <tool and model with version>
  <address>` ([docs/ENGINEERING.md](docs/ENGINEERING.md#build-and-test)). An unsigned commit is refused.
