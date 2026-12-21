# 248 — Commit message gate: task reference and agent signature

> **Closed 2026-12-21: `commit-msg` enforces both the task reference and the agent trailer (`a3a3c8c`); the rule is stated in `docs/ENGINEERING.md`. Control cases: unsigned rejected, ticketless rejected, both accepted, `AGENT_MANUAL_COMMIT=1` manual route accepted.**

- Stage: hygiene (workflow)
- Module: `scripts/hooks/commit-msg`, `docs/ENGINEERING.md`
- Depends on: #239, agent attribution hooks (`581ee94`)
- Complexity: quick_win
- Touches: `scripts/hooks/commit-msg`, `docs/ENGINEERING.md`

## Why

Every commit must name the task it serves and whoever wrote it. The task reference is the only
record that travels with the code (it survives a repository move; a PR description does not), and
the `Co-Authored-By` trailer keeps agent-assisted work visible in `git log` and `git blame`. The
attribution hooks enforce only the trailer; the task reference is a written rule without a check.

## Scope

- `commit-msg` requires a task reference (`#NNN` or `task-NNN`) in addition to the agent trailer.
  Merge, revert and autosquash messages stay exempt like the trailer check.
- `docs/ENGINEERING.md` states both requirements once.
- Control case: a message without the reference is refused; with it, accepted.

## Definition of Done

- [x] `commit-msg` refuses a message with no task reference and accepts one with `#248`.
- [x] A hand-made commit keeps the documented bypass (`git commit --no-verify`).
- [x] `docs/ENGINEERING.md` names both requirements.
