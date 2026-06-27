# Backlog

One task — one `.md`. Lifecycle by directories:

- `new/` — created, not yet in work.
- `wip/` — in work (has "Start date:" line).
- `completed/` — done **and turned into documentation**: task augmented with
  DoD sections **How it works / What controls it / What it connects to / Diagnostics**, plus
  link to gate image and tests. So `completed/` becomes living system documentation between sessions.

Don't mix multiple tasks in one file. Moving between directories — manual
or via skills (`/backlog-review` only proposes, doesn't move).

## Task header

```
- Stage: <0 foundation | 1..6>
- Module: <INGEST|PREDICATES|CDT|WALLS|DCEL|INTERPOLATE|CONTOUR|GEOMORPH|ROUTING|VALIDATE|BUILD|TOOLS|TESTS|GATES|DOCS>
- Complexity: <quick_win | medium | hard>
- Depends on: <NNN | —>
- Blocks: <NNN | —>
```

Gate rule: task for stage N does not start until there is a gate image for stage N−1.
Method without public source → `needs-citation`, this is a stop point (CLAUDE.md §1).

## Current milestone

**M1 — Stage 1 gate on analytics** (first visible goal): sparse chart over
hillshade of hidden truth (`001`–`010`). **M2 — same gate on real public data**
(EMODnet + NOAA ENC S-57): `011`–`013`. See [docs/ROADMAP.md](../docs/ROADMAP.md).
