Break down open GitHub issues of this repo into backlog tasks.

No arguments. Skill pulls all **open** issues via `gh`, for each decides: create new tasks in `backlog/new/`
or update existing ones, then comments on issue with list of created/updated and closes.

## Invariants

- **Open issue = not yet processed.** Closing is the only "done" marker. Do not add labels.
- **Folder for new tasks: `backlog/new/`.** Even if task is clearly urgent — let user move to `wip/`.
- **Never commit.** Skill only writes files and works with GitHub. Commit — separately via `/commit`.
- **Ask on doubt, not on every action.** Safe cases (new issue without duplicates, clear 1-to-1 mapping, distinct subtasks) — proceed without confirmation. Doubtful (updating existing task, vague scope, incomplete issue coverage) — ask.

## Steps

### 1. Get open issues

```
gh issue list --state open --json number,title,body,author,createdAt,labels --limit 50
```

If empty — say "no open issues" and stop.

### 2. For each issue — classify

Read `title + body`. Decide:

**How many tasks does this issue spawn?**
- **N tasks** if body has explicit numbered list of subtasks: markers `Issue 1 — …`, `## Issue 1`, `### 1.`, `1. **Title**` in sequence, or "findings" table. Example: issue with `Issue 1 — Stage 1 gate…` × 6.
- **1 task** in all other cases, including regular numbered lists within plan (`1. step … 2. step …`) and issue plans.
- If unsure — show user finding headers, ask "N separate / one rollup / hybrid".

**Is issue related to an existing task?**
- Grep body for mentions of `#NNN` / `NNN_...` / filenames from `backlog/`.
- If issue mentions draft `NNN_*.md` — this is the update candidate.
- Additionally: grep keywords from title across `backlog/new/`, `backlog/wip/`, `backlog/completed/`. Show hits.

### 3. For each finding — action

**A. Create new task.** Conditions: no similar in backlog, or user confirmed "new".

Follow convention (see examples in `backlog/new/`):
- ID = `max(NNN from backlog/{new,wip,completed}) + 1`, pad to 3 digits. For multiple new tasks from one issue — issue consecutive IDs.
- Name: `NNN_<priority>_<slug>.md`, where `slug` — snake_case from finding header, `priority` = `blk` / `crt` / `maj` / `min`.
- Priority — from issue: look for words `critical`, `major`, `minor`, `blocker` in finding body. Default `min`.
- Module — by content: INGEST / PREDICATES / CDT / WALLS / DCEL / INTERPOLATE / CONTOUR / GEOMORPH / ROUTING / VALIDATE / BUILD / TOOLS / TESTS / GATES / DOCS.
- Stage — from BRIEF.md (which stage the task belongs to).
- In header add `**Related:** #<issue_number> (gh)` for back link.
- In `## Context` — brief excerpt from finding body (1–3 paragraphs), do not copy whole.
- In `## Execution Plan` — concrete steps if present in issue. If no steps — `- [ ] TODO: break into steps`.

Template from existing files in `backlog/`.

**B. Update existing task.** Conditions: user confirmed that task in backlog covers finding.

- Open file, read in full.
- Show user: "issue #X adds this info to task #Y. What exactly to add?" — propose concrete patch (one–two lines in `## Context` / new item in `## Execution Plan` / update `**Related:**`).
- Apply via Edit.
- In `**Related:**` add `#<issue_number> (gh)` if not already there.

**C. Skip.** Conditions: issue is a question/discussion/spam, no action needed.
- Ask user: "Close as not-actionable, or leave open?"

### 4. Comment and close issue

After all findings in issue are processed:

```bash
gh issue comment <N> --body "$(cat <<'EOF'
Broken down into backlog tasks:

- Created: #NNN [title] — `backlog/new/NNN_..._....md`
- Updated: #MMM [title] — `backlog/new/MMM_..._....md` (added: ...)

EOF
)"
```

Then:
```bash
gh issue close <N>
```

**When to ask before closing:**
- Fewer tasks found than expected from body (some findings not covered).
- All actions — only updates to existing tasks (issue did not add new work — should it stay open?).
- Issue contains question to user or expects reply.

In safe case (new tasks created, clearly cover full issue scope) — close without confirmation, comment already explains everything.

### 5. Summary

Brief to chat: how many issues processed, how many tasks created/updated, how many issues closed, how many remain open and why.

## When to stop and ask

- Issue mentions existing task but content diverges from file — ask which version is true.
- Issue looks like rollup of several tasks but boundaries are fuzzy — show draft breakdown.
- Numbered list looks like subtasks but could be just steps of one task — ask.
- Issue touches topic clearly outside nearest stage (Milestone) — ask, to `new/` or defer.
- When updating existing task, changes are large (> 10 lines of patch) — show diff, ask.

## Do NOT

- Do not move tasks between `new/` / `wip/` / `completed/` (that is work for `/issue`, `/checkpoint`).
- Do not close issue without comment with links to tasks.
- Do not commit created files — user does it via `/commit`.
- Do not add labels to GitHub.
