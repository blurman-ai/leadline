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
   - Ask the user: "Move to wip and start?" — if yes, `git mv` to `backlog/wip/` and add `**Start Date:** <today>`, set status to `wip`.
   - If no, treat as read-only briefing.

7. Extract and display key context from the local file:
   - Title (first line `# ...`) + path to file.
   - **Goal** (purpose of task).
   - **Stage** and **Module**.
   - **Done** (current status).
   - **In progress** / **Next steps**.
   - **Key decisions**.
   - **Changed files** (with commit SHAs if available).
   - **Depends on / Blocks / Related** — if present, resolve IDs to neighboring task names.

8. Resume work based on **In progress** / **Next steps**.

9. Update progress via `/checkpoint` as you go.

Example:
```
/issue 3
→ Found: backlog/wip/003_blk_cdt_foundation.md
→ Status: wip (started 2026-06-15)
→ Goal: implement CDT core on constrained half-edge
→ Stage: 2 (CDT)
→ Module: CDT
→ Done:
  - DCEL skeleton (commit a1b2c3d)
  - Edge insertion algorithm (commit e4f5g6h)
→ Next steps:
  1. Wire in constrain-edges (walls, contours)
  2. Cover with fixture fixtures/cdt/constrained_edges/
→ Continuing from step 1…
```
