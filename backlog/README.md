# Backlog

The current queue is [QUEUE.md](QUEUE.md).

## Writing a task

Lead with the question or the change needed and why it matters. Keep the original scope,
including words like “all”. Link to the evidence and to [project rules](../AGENTS.md)
instead of copying them into the ticket.

For open research, leave the route open. State what a useful answer would let us decide.
A suggested method or example remains optional unless the author explicitly requires it.
The researcher chooses the check sounding before each experiment and records it in the
[ledger](../docs/RESEARCH_LOOP.md#the-iteration-inside-one-ticket).
For a specific fix or measurement, name the case, command and expected result.

## Lifecycle

One Markdown file per ticket. Include the stage, module, real dependencies and a short
`Complexity:` estimate (quick_win, medium or hard) based on the code. Split work longer
than one agent-day into independently verifiable results.

- `new/` holds queued work. Move assigned work to `wip/` with its start date.
- `wip/` holds at most three active tickets. Requeue paused work or park it in `future/`
  with a reason to revisit it.
- The move is part of the work: commit `new/ → wip/` when you start, and the `wip/ → completed/`
  move in the same commit that closes the ticket.
- `completed/` records the outcome, evidence and how to reproduce it. For a feature, explain
  how it works, its controls, connections, diagnostics, tests and gate image.

A research ticket ends with either a #161 default promotion or deletion of its experimental
flag. A temporary opt-in flag may exist only while an active ticket owns it; when the ticket
closes without a promotion, remove the flag from the product CLI and `leadline params --json`
(the struct field may stay for `leadline_lab` callers). See
[PARAM_FLAG_AUDIT.md](../docs/PARAM_FLAG_AUDIT.md).

Mark a target met only when the evidence supports it. If a result falls short, leave the target
unchecked and record the measurement. A research question can have a negative answer.
Keep a delivery ticket open until its target is met or the author revises it in `DECISIONS.md`.
Use [the project workflow](../AGENTS.md#tasks--development-workflow) for integration.
For insertion promotion include a geometry-only control to distinguish mesh resolution
from height effects. Coplanar P1 insertion alone cannot demonstrate a geomorphology gain.
