Update checkpoint of current task in progress — refresh progress, move items
between "In progress" and "Done".

Adapted from codex skill `checkpoint` for leadline's rhythm: instead of one file
`../docs/wip`, the checkpoint is maintained in a **per-task** file `backlog/wip/NNN_*.md` (see
AGENTS.md → "Tasks & development workflow"). Called during work from `/issue`
(step 9) or manually: `/checkpoint` (current task) / `/checkpoint NNN` (specific).

The skill **only updates task status** — it does not edit code, does not commit, and does not move
files between `new/`/`wip/`/`completed/` (that is done by `/issue`). Idempotent.

## Workflow

1. **Find task:**
   - If argument `NNN` is given → find `backlog/wip/{NNN}_*.md` (pad ID to 3 digits).
   - Without argument → find current wip task:
     ```
     Glob(pattern="*.md", path="backlog/wip")
     ```
     If one file — use it. If several — show list (path + first line `# ...`) and ask which to update. If empty — say no active
     task in `backlog/wip/` and suggest `/issue NNN` to start.

2. **Read the file in full** before editing (AGENTS.md rule).

3. **Update sections** based on actual progress — only change what has actually
   changed, no duplicates or filler:
   - **Done** — move completed items here (with commit SHA if available).
   - **In progress** / **Next steps** — refresh.
   - **Key decisions** — add new decisions (with brief rationale).
   - **Changed files** — update list (paths + SHA).
   - **Gate** — if the stage produced an image, point to it (`gates/*`, see
     `gates/*_GALLERY.md`; PNG files themselves are not committed to repo).

4. **Skeptic pass before concluding** ([Self-check](../../docs/RESEARCH_LOOP.md#self-check)): do not record
   "done" just because code ran — verify that the item is truly closed (test/gate),
   not just "code executed". If uncertainty remains — reflect it in "In progress".

5. Briefly report what moved. The checkpoint itself leaves delivery to the active assignment.
