# 183 — Data licensing, terms of use and the advisory disclaimer

- Stage: web
- Module: DOCS / LEGAL
- Complexity: medium — corpus sources (NOAA, JP, GR, NO, AU cells), BRIEF §0.5 framing, export metadata (#180)
- Depends on: —
- Blocks: #185
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: docs/legal/ (new), docs/DATA_SOURCES.md (new)
- Executor: human (legal review) + agent drafts
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
The service shows and lets users process only data they may use, every output carries the advisory / not-for-navigation statement, and users accept terms that say so.

## Why (evidence)
The 2026-12 corpus mixes NOAA ENC (public) with JP/GR/NO/AU cells whose redistribution terms differ. A public service that renders depths can be mistaken for navigational data (BRIEF §0.5). This needs a decision before any public URL.

## Scope
- Per-source licence table (who may view, process, download derived products); only cleared sources in sample/gallery charts.
- Terms of use + privacy policy (user uploads stay theirs; responsibility for upload rights).
- Disclaimer in UI, every export header/metadata, every PNG figure (non-removable).
- Get the terms reviewed by a lawyer before public beta.

## Definition of Done
- [ ] Licence table committed; gallery uses only cleared data; disclaimer present in all export formats (test).

## Rules
Work in branch `t/183-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
