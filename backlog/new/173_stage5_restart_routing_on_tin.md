# 173 — Stage 5 restart: passability + route search on the TIN, three-mode figure

- Stage: 5
- Module: ROUTING
- Complexity: hard — new src/routing/; existing tickets 034 (passability), 035 (three-mode figure), 037 (gate) to be re-estimated against #161/#171
- Depends on: #171, #172
- Blocks: #174
- Wave: 5 (start when every "Depends on" ticket is merged)
- Touches: src/routing/ (new), tests/routing_* (new), tools/plot_routing.py (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Deliver BRIEF's market figure: the same DEPARE 10–20 area at draft 12.5 m under raw-chart, naive and advisory-reconstruction modes, with a route and confidence visible in mode 3.

## Why (evidence)
Nothing under `src/routing/` exists; 034–037 have not moved since 2026-06-27. This figure is the project's headline claim (BRIEF §0.5 use case 1, §6 Stage 5) — without it goal 2's story has no punchline.

## Scope
- 034 passability (Go / Caution / NoGo with confidence transfer) — as specified, on the product TIN.
- Route search: A* over the TIN face-dual graph, cost = length × (1 + λ·(1 − confidence)), NoGo faces blocked, walls impassable.
- Mode 1 raw chart: DEPARE band treated as its shallow bound (conservative); mode 2 naive P1; mode 3 product surface.
- 036 AIS overlay stays optional (public Marine Cadastre data only).

## Definition of Done
- [ ] Gate: three-mode panel with caveat text inside the figure; tests from 034 + route determinism.
- [ ] Works on one synthetic and one real chart.

## Rules
Work in branch `t/173-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
