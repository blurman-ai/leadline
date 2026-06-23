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
   - Treat as read-only documentation. Tell the user: «Задача завершена (`backlog/completed/`), показываю как справку».
   - Summarize sections **Цель**, **Как работает**, **Ключевые решения**, **Изменённые файлы**, **Гейт** and stop. Do not propose continuation unless the user asks.
   - Exception: if the user explicitly says «переоткрыть» / «вернуть в wip», move the file to `backlog/wip/`, set `**Статус:** wip` and `**Дата старта:** <today>`.

6. **If file is in `backlog/new/`**:
   - Ask the user: «Перевести в wip и стартовать?» — if yes, `git mv` to `backlog/wip/` and add `**Дата старта:** <today>`, set status to `wip`.
   - If no, treat as read-only briefing.

7. Extract and display key context from the local file:
   - Заголовок (первая строка `# ...`) + путь к файлу.
   - **Цель** (зачем задача).
   - **Стадия** и **Модуль**.
   - **Сделано** (текущий статус).
   - **В работе** / **Следующие шаги**.
   - **Ключевые решения**.
   - **Изменённые файлы** (с SHA коммитов, если есть).
   - **Зависит от / Блокирует / Related** — если есть, прорезолвить ID в имена соседних задач.

8. Resume work based on **В работе** / **Следующие шаги**.

9. Update progress via `/checkpoint` as you go.

Example:
```
/issue 3
→ Found: backlog/wip/003_blk_cdt_foundation.md
→ Status: wip (started 2026-06-15)
→ Цель: реализовать ядро CDT на constrained half-edge
→ Стадия: 2 (CDT)
→ Модуль: CDT
→ Сделано:
  - DCEL skeleton (commit a1b2c3d)
  - Edge insertion algorithm (commit e4f5g6h)
→ Следующие шаги:
  1. Подключить constrain-edges (стены, контуры)
  2. Покрыть фикстурой fixtures/cdt/constrained_edges/
→ Continuing from step 1…
```
