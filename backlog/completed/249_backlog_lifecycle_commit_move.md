# 249 — Backlog lifecycle: the wip/completed move is committed with the work

- Stage: hygiene (workflow)
- Module: `backlog/README.md`
- Depends on: #248 (commit message gate)
- Complexity: quick_win
- Touches: `backlog/README.md`, `backlog/completed/249_backlog_lifecycle_commit_move.md`

## Why

The commit message names the task (#248), but the task file's state is the record of whether
the work is open or closed. If the move to `wip/` or `completed/` is left uncommitted, the
history shows work without its state: an open task looks closed, a closed one looks open.

## Scope

- `backlog/README.md`: starting a task commits `new/ → wip/` (with the start date); closing it
  commits `wip/ → completed/` in the same commit as the closing work.
- Same rule as ers `backlog/README.md` ("Перенос между каталогами — вручную, в том же коммите,
  который закрывает/открывает работу").

## Definition of Done

- [x] The rule is written in `backlog/README.md`.
- [x] This ticket itself moves to `completed/` in the commit that closes it.
