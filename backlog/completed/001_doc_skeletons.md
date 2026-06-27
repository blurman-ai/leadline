# 001 — Document skeletons: GLOSSARY / DECISIONS / TIMELOG / THIRD_PARTY

- Stage: 0 (foundation)
- Module: DOCS
- Complexity: quick_win
- Depends on: —
- Blocks: everything (citation and logging discipline needed from the first code commit)

## Goal

Set up four documents that anchor clean-room discipline and the article body,
so each subsequent commit can honestly cite a source and record time.

## What to do

- `GLOSSARY.md` — one term per line: definition in own words + one
  public source. Seed with terms from BRIEF §3 (isobath, sounding, DEPARE, CDT,
  DCEL, exact predicates, TIN contouring, slope/flow over TIN).
- `DECISIONS.md` — decision log: date, decision, **public source**, rationale.
  First entry — "exact integer predicates instead of double" (BRIEF §2).
- `TIMELOG.md` — append-only log: per stage/task, time and iteration count. Header +
  entry format.
- `THIRD_PARTY.md` — table of external code: component, version, license, why.

## Acceptance (DoD)

- All four files exist, with header and at least one meaningful entry.
- GLOSSARY: no term without a public source.
- Formats suitable for appending via `/status-review` skill (TIMELOG/DECISIONS/THIRD_PARTY).

## Public sources

IHO S-4/S-32, S-57; Shewchuk 1997 (predicates); de Berg et al. *Computational Geometry* —
all already listed in BRIEF §3.

## Clean-room notes

Definitions — own words drawn from public sources.

---

## Result (completed 2026-06-19)
- **Implemented:** GLOSSARY.md, DECISIONS.md, TIMELOG.md, THIRD_PARTY.md.
- **How it works:** GLOSSARY — term + public source; DECISIONS — decision+source+rationale; TIMELOG — append-only log of time/iterations; THIRD_PARTY — external code/data + licenses.
- **Verified:** files with headers and entries; no GLOSSARY term without public source.
- **Connects to:** feeds `/status-review` discipline (DECISIONS/TIMELOG/THIRD_PARTY) and clean-room.
