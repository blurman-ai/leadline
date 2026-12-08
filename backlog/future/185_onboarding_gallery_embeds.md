# 185 — Onboarding, sample charts, public gallery and embeddable figures

- Stage: web
- Module: VIEWER / DOCS
- Complexity: medium — #178 client routes, #181 share links, #183 cleared data, figure export
- Depends on: #178, #181, #183
- Blocks: —
- Wave: 5 (start when every "Depends on" ticket is merged)
- Touches: web/client/src/onboarding/, web/client/src/gallery/, web/gateway/gallery/
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Goal
A new user reaches a convincing result in under five minutes on a sample chart; any run can be published to a gallery and embedded as an interactive figure (A/B swipe, section, three-mode route) — the same embeds illustrate the article.

## Why (evidence)
External users judge a tool in the first minutes; Leapfrog and Surfer reviews praise ease of getting a first result. The article (goal 2) is stronger with live figures readers can poke than with PNGs.

## Scope
- 3–5 sample charts from cleared public data with pre-computed runs.
- Guided first run: pick sample → see naive vs reconstruction swipe → move one knob → draw a section.
- Gallery: public read-only runs with permalink; embed snippet (iframe) for A/B swipe and route figure.
- Empty states and inline help for every knob (text from the #162 schema).
- Sign-in screen and project list in the client (API from #181).

## Definition of Done
- [ ] First-run task completed by 3 outside testers in < 5 min without help.
- [ ] Article draft embeds at least two live figures.

## Rules
Work in branch `t/185-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
