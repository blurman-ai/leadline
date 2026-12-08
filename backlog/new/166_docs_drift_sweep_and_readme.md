# 166 — Docs drift sweep, README for the public repo, and a staleness check

- Stage: 0
- Module: DOCS
- Complexity: quick_win — CLAUDE.md, STATUS.md, docs/ROADMAP.md, backlog/EXECUTION_QUEUE.md, backlog/new/156_*.md
- Depends on: —
- Blocks: #172
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: CLAUDE.md, STATUS.md, docs/ROADMAP.md, README.md (new), backlog/new/156_* → completed/, scripts/doc_staleness.sh (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
The documents an agent reads first agree with the code as of today, and a check flags when they drift.

## Why (evidence)
Found on 2026-12-08: CLAUDE.md still says *Current state: greenfield. Only BRIEF.md exists*; STATUS (2026-12-04) does not mention #158–#160/tension_surface and says the GitHub repo is private while it is public; ROADMAP is dated 2026-12-03; EXECUTION_QUEUE names #156 as active P0 although `f7a228c` merged it as an honest negative and its file sits in `new/`; there is no README.md at the root of a public portfolio repo.

## Scope
- Fix the items above; move #156 to `completed/` with its verdict; add to CLAUDE.md §5 the rule from #161 (*the product default changes only with a hold-out gate report + DECISIONS entry*) and the WIP ≤ 3 rule.
- Add README.md: what it is (advisory framing first), one figure, build/run in 5 commands, links to BRIEF/STATUS/gallery.
- `scripts/doc_staleness.sh` in CI (warning): STATUS/ROADMAP older than the newest `src/` commit by >7 days.

## Definition of Done
- [ ] Agent session started cold reads CLAUDE.md → STATUS and gets the current default and the active ticket right.
- [ ] README renders on GitHub with a figure.

## Rules
Work in branch `t/166-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
