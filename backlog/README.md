# Backlog

One task — one `.md`. Lifecycle by directories:

- `new/` — created, not yet in work.
- `wip/` — in work (has "Start date:" line).
- `completed/` — done **and turned into documentation**: task augmented with
  DoD sections **How it works / What controls it / What it connects to / Diagnostics**, plus
  link to gate image and tests. So `completed/` becomes living system documentation between sessions.

`wip/` is a hard WIP limit: **at most 3 tickets**. It is not a parking lot — a ticket stays there
only while someone is actively working on it. When work pauses, decide immediately: move it back to
`new/` with a re-measured estimate, park it in `future/` with a revival trigger, or close it in
`completed/` with its verdict.

Don't mix multiple tasks in one file. Moving between directories — manual
or via skills (`/backlog-review` only proposes, doesn't move).

## Done and integration rules

- A DoD checkbox is `[x]` only when the stated target is met. If the measured result misses the target,
  leave it `[ ]` and record the exact measurement. The ticket may be closed only after the author accepts
  the result as a revised target in `DECISIONS.md` or after follow-up work meets the original target.
- In orchestrated waves, a ticket is integrated only after the pushed `master` head has a completed green
  GitHub CI run (`gh run list` / `gh run view`). Local Debug `ctest` is necessary but not sufficient.
- Shape/insertion promotion is never accepted merely because the variant is not worse than naive. The
  report must include the geometry-only insertion control and must separate mesh-resolution effects from
  height-evidence effects. Coplanar P1 insertion is resolution scaffolding, not a geomorphology result.

## Task header

```
- Stage: <0 foundation | 1..6>
- Module: <INGEST|PREDICATES|CDT|WALLS|DCEL|INTERPOLATE|CONTOUR|GEOMORPH|ROUTING|VALIDATE|BUILD|TOOLS|TESTS|GATES|DOCS>
- Complexity: <quick_win | medium | hard> — <one-line basis: which files/sites, shared modules, deps>
- Depends on: <NNN | —>
- Blocks: <NNN | —>
```

**Estimate complexity at creation, with the code open, and record its basis** (mandatory — no field is a
smell). A task is usually born from touching something, so that is the one moment the estimate is a
*measurement*, not a title-guess: name what it actually touches (`medium — shared isoStats + ~10 inspect_at
length sites, direction-dependent`), not just the tier. The basis is what makes the estimate auditable and
its *staleness visible* — an estimate decays as the code moves under it (JOURNEY 2026-07-18: #137 became
medium once #133 changed the ingest; #128 became risky once the baselines were re-cut). A later reader
adjusts the tier only after re-opening the code, and says so — never re-guesses from the title (see
`/backlog-review`).

Gate rule: task for stage N does not start until there is a gate image for stage N−1.
Method without public source → `needs-citation`, this is a stop point (CLAUDE.md §1).

## Current milestone

**M1 — Stage 1 gate on analytics** (first visible goal): sparse chart over
hillshade of hidden truth (`001`–`010`). **M2 — same gate on real public data**
(EMODnet + NOAA ENC S-57): `011`–`013`. See [docs/ROADMAP.md](../docs/ROADMAP.md).
