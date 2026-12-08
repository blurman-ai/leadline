# 164 — Reproducible gate trail: committed manifest + regenerate script for gitignored gate images

- Stage: 0
- Module: GATES / DOCS
- Complexity: quick_win — .gitignore (/gates/*.png), gates/ (only .gitkeep on GitHub), tools/*_gate + plot_*.py
- Depends on: —
- Blocks: #172
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: gates/MANIFEST.md (new), scripts/regen_gates.sh (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Anyone with a clone can see which gate image accepted which stage, from which commit and command, and regenerate it; the images themselves can live outside git (release assets / LFS) but the trail is in git.

## Why (evidence)
BRIEF §6 makes gate images the acceptance criterion and §5 puts them in `gates/`, yet on GitHub `gates/` contains only `.gitkeep` — the 2026-06 convention change made all images local to the author's machine. The public repo therefore cannot show that any stage was accepted, and the article's figures are not reproducible by a reader (BRIEF §7).

## Scope
- `gates/MANIFEST.md`: one row per accepted gate — stage/ticket, file name, sha256, commit, exact command, date, author verdict.
- `scripts/regen_gates.sh <ticket|all>` re-runs the commands.
- Upload the accepted set (Stages 1–3 + Stage 4 headline) as a GitHub release asset or LFS.

## Definition of Done
- [ ] Manifest covers every closed stage gate; regen script reproduces at least Stage 2 and Stage 3 images byte- or visually-identical.
- [ ] README links to the gallery.

## Rules
Work in branch `t/164-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
