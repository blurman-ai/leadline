Review backlog: find stale tasks, assess complexity, highlight quick wins.

No arguments. Run as `/backlog-review`.

Adapted from archcheck project for leadline's document model (stages + gates).

## Document contract (ownership)

| Document | Stores | Time | Update trigger |
|---|---|---|---|
| `backlog/new/` | queue of not-yet-started tasks | present | new task, rollback from `wip/` |
| `backlog/wip/` | tasks in progress (has `Start Date:`) | present | task started, `/checkpoint` |
| `backlog/completed/` | finished tasks + documentation (DoD sections) | past, append-only | stage closed |
| `backlog/backlog_review.md` | snapshot of queue + classification | present | this skill |

**Files managed by this skill:** `backlog/*`.
**Files under `/status-review`:** `TIMELOG.md`, `DECISIONS.md`, `THIRD_PARTY.md`, `gates/`. No overlap.
**This skill does NOT edit** `BRIEF.md` / `AGENTS.md` / `GLOSSARY.md` / spec / framing.

## Steps

1. **Collect all tasks:**
   ```
   Glob(pattern="**/*.md", path="backlog")
   ```
   Read each one (can use parallel `general-purpose` agents in groups of 5–10, model=sonnet).

2. **Classify active tasks** (`new/` + `wip/`):
   - **Complexity — INHERIT, do not re-guess.** Read the creator's `Complexity:` field (set at creation
     with the code open — it is a measurement; the title is not). **Carry it through unchanged by
     default.** You may adjust the tier ONLY after re-opening the code, and you must say so in the report
     (`re-scoped medium→quick_win: read src/…, it is a one-line change`). **Never downgrade from the title**
     — that is exactly the error JOURNEY 2026-07-18 records (six tasks tagged `quick_win` from their titles;
     116/115 already carried `small-medium`/`medium`; none survived contact with the code). Be *most*
     sceptical of anything that looks like a quick_win — it is the tier most likely to be wishful. A task
     with **no** `Complexity:` field → mark `unknown`, do not invent a rosy one; flag it for the author to
     set (a missing estimate is a smell, per `backlog/README.md`).
   - **Module:** INGEST / PREDICATES / CDT / WALLS / DCEL / INTERPOLATE / CONTOUR /
     GEOMORPH / ROUTING / VALIDATE / BUILD / TOOLS / TESTS / GATES / DOCS.
   - **Stage** (BRIEF.md §6): 1–6, which one it belongs to.
   - **Blockers / dependencies** — from `Blocked:` / `Blocks:` sections. Remember the gate rule:
     a stage N task is blocked until stage N−1's gate image exists.
   - **Is there real analysis or is it a template with no content.**
   - **Clean-room flag:** a task requiring a method without a public source is marked
     `needs-citation` — this is not quick_win, it is a stop point (see AGENTS.md §1).

3. **Find stale items:**
   - Files with no updates for > 30 days (per `git log`).
   - Tasks whose outcome is already closed by another task in `completed/`.
   - Templates without analysis that have not moved.

   For each, propose: **Delete** (empty template) / **Move to completed** (has valuable
   analysis, even if done differently) / **Keep** (justified plan for later).

4. **Find duplicates** — tasks overlapping in meaning. Propose to merge or add `Related:`.

5. **Summary report** — save to `backlog/backlog_review.md` with date:

   ### Stale
   | File | Reason | Recommendation |
   ### Quick wins
   | File | Goal | Module | Stage |
   ### Medium tasks
   | File | Goal | Module | Stage | Complexity |
   ### Hard / blocked
   | File | Blocker |
   ### Without analysis / needs-citation
   | File | What's missing |
   ### Duplicates / related
   | Files | Proposal |

6. **Summary to user:** total tasks / stale / quick wins / needs analysis /
   blocked / needs-citation.

## What it does NOT do

- Does not edit `TIMELOG.md` / `DECISIONS.md` / `THIRD_PARTY.md` / `gates/` — that is `/status-review`.
- Does not edit `BRIEF.md` / `AGENTS.md` / `GLOSSARY.md` — that is design / framing.
- Does not move tasks between `new/` / `wip/` / `completed/` itself — only proposes.
- Does not commit. Only writes to `backlog/backlog_review.md` and shows summary.
- Does not run build / tests / render.

## Tone

Dry, in tables. Group by module and stage, not by date. Cross-check with `completed/` —
do not miss already completed work. Call stale work out directly.
