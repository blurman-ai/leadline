# 121 — Local knowledge base: consolidate ALL external findings into docs/refs

- Stage: cross-cutting (docs/infrastructure)
- Module: DOCS
- Complexity: medium (agent-executable, Sonnet)
- Status: new (2026-07-10, author order: "чтобы больше не скачивать — полный контекст локально")

## Goal

Every external method/claim this project relies on must have a LOCAL md digest under `docs/refs/`,
so future sessions never re-search the web for already-settled knowledge. One file per topic
cluster, same style as the two existing digests (`THALWEG_CHANNEL_ALGO_DIGEST.md`,
`SYNTHETIC_FIXTURE_DESIGN_DIGEST.md`): claim → best citations formatted for DECISIONS.md → key
supporting sentence → confidence flag (verified from document vs search-snippet only).

## Scope (where cited-but-not-digested knowledge lives)

- `GLOSSARY.md`, `DECISIONS.md`, `THIRD_PARTY.md` — every cited method.
- `docs/ALGO_WIKI.md` — per-algorithm verdicts referencing papers.
- `backlog/**/*.md` "Public sources" sections (069/083/084/088/090/091/092/108/113/117/118/120...).
- `docs/JOURNEY.md` — inline citations.
- Existing digests in `docs/refs/` (do not duplicate; extend README index).

## DoD (machine-checkable)

1. `docs/refs/README.md` index: every digest listed with one-line scope + license/URL notes.
2. Each digest: citations complete enough to reconstruct a DECISIONS entry without the web.
3. A coverage table in README: cited source → digest file (or explicit "not digested: reason").
4. Contradiction check (main session, NOT the agent): new digests vs ALGO_WIKI/DECISIONS/existing
   digests — contradictions recorded in JOURNEY with how they were resolved.

## Constraints

Clean-room: digests summarize PUBLISHED methods with citations; no proprietary material; flag
snippet-confidence claims explicitly. WebFetch may be blocked in the sandbox — fall back to search
extracts and mark confidence accordingly (do not fabricate page/section anchors).

## Completed 2026-07-10 — how it works / what it connects to

Delivered by a Sonnet sub-agent + a main-session counter-check. `docs/refs/` now holds 9 digests
(7 new: CDT_PREDICATES, CONTOUR_SKELETON_MEDIAL_AXIS, CORRESPONDENCE_SLOPE_LINES,
TERRAIN_MORPHOMETRY_FLOW, TIN_INTERPOLATION_SMOOTHNESS, CHART_STANDARDS_GENERALIZATION,
ROUTING_UKC_CONFIDENCE) + README with the index and the coverage table (source cluster -> digest /
reason not digested). ~183 citation entries; confidence flags per entry — 6 re-verified live,
139 condensed from the project's own verified dossier (docs/GEOMORPHOLOGY_METHODS.md), stop-flags
carried verbatim.

Counter-check (DoD #4, main session): one REAL doc lag found and fixed — GLOSSARY still sold the
Wood-1996 per-face plan-curvature sign as the operative Channel/Ridge definition after #108/#113
rejected it (fixed; JOURNEY 2026-07-10 records it); Karl-vs-Kai Hormann collision confirmed
already-handled and the warning propagated into the digest; Prasad 1997 (CAT) full citation
recovered (CNLS Newsletter 139, LANL LALP-97-010-139); several [incomplete] citations flagged.

How to use: check `docs/refs/README.md` coverage table BEFORE any web research; new literature →
digest here first, then an ALGO_WIKI entry (memory: algo-wiki-judgment-layer). NOTE: docs/refs/ is
directory-gitignored (meant for bulky PDFs) — md digests are tracked via `git add -f`.

How to diagnose: a digest claim vs project behavior mismatch → the digest's confidence flag tells
whether to re-verify the source or suspect the local condensation; contradictions go to JOURNEY.
