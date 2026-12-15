Continue working on a task from the local backlog.

Argument: task ID (NNN) or filename pattern (e.g. `/issue 008`, `/issue 8`, `/issue dependency_graph`).

Steps:

1. Parse argument:
   - If matches `^\d+[a-z]?$` (digits, optionally followed by a single letter like `008a`): task ID.
   - Otherwise: filename substring pattern (snake_case).

2. Find matching file in **all** backlog dirs — `new/`, `wip/`, `completed/`:
   ```
   Glob(pattern="{NNN}_*.md", path="backlog/new")
   Glob(pattern="{NNN}_*.md", path="backlog/wip")
   Glob(pattern="{NNN}_*.md", path="backlog/completed")
   ```
   For ID: `{NNN}` is the argument zero-padded to 3 digits (e.g. `8` → `008`). If no match, retry without padding (e.g. `8_*.md`) — some legacy IDs may exist.

   For filename pattern: `*{pattern}*.md` in the same three dirs.

3. If multiple matches across dirs: show the list (path + first line) and ask the user to clarify.

4. Read the matched file.

5. **If file was found in `backlog/completed/`**:
   - Treat as read-only documentation. Tell the user: "Task completed (`backlog/completed/`), showing as reference".
   - Summarize sections **Goal**, **How it works**, **Key decisions**, **Changed files**, **Gate** and stop. Do not propose continuation unless the user asks.
   - Exception: if the user explicitly says "reopen" / "return to wip", move the file to `backlog/wip/`, set `**Status:** wip` and `**Start Date:** <today>`.

6. **If file is in `backlog/new/`**:
   - For a briefing, keep the file in place. For assigned work, follow the WIP limit,
     move the file to `backlog/wip/` and record the start date.

7. Summarize the question and the evidence that matters for the next decision.

8. Resume from the verified state. For research, choose the next experiment using the
   [research guide](../../docs/RESEARCH_LOOP.md). Keep earlier proposals open to revision.

9. Update progress via `/checkpoint` as you go.
