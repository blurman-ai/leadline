# 202 — CI scope: master-only set with archcheck, markdown changes run nothing

- Stage: infrastructure
- Module: CI / GATES
- Size: at most one agent-day
- Depends on: —
- Blocks: nothing product-side; it clears the 13–14 min toll on every PR and on every push to `master`
- Touches: `.github/workflows/ci.yml`, `AGENTS.md` (the "master takes changes only through a PR" rule),
  `DECISIONS.md`, a committed archcheck baseline, branch protection on `master`
- Executor: agent for the workflow, docs and baseline; the branch-protection change is the author's (owner
  token) unless he approves it explicitly in the ticket
- Filed: 2026-12-14, author's decision in the leadline thread

## Decision (author, 2026-12-14)

1. **Markdown-only changes run no checks, anywhere.**
2. **Pull requests run no checks.** The gate is the local `scripts/check.sh`; the author runs it before
   pushing. CI is not the review surface.
3. **The set runs on push to `master`** and it **includes archcheck**.
4. **No scheduled or nightly runs.**

## Why

- **The toll is fixed and large.** A full run is 8 jobs, 13–14 min wall (run `49259540223`,
  09:56:36 → 10:09:55). The long pole is `Static analysis (cppcheck + lizard + clang-tidy)` at 13 min;
  builds are 3–7 min. Nothing in the pipeline looks at the size of the change: PR #12 touched three
  markdown files and paid the whole matrix.
- **Serial merges cancel each other.** Merging PRs back to back starts a master run per merge and
  `concurrency.cancel-in-progress` kills the previous one (three runs at 09:33, two cancelled).
- **Archcheck does not gate on a PR, and no longer gates at all.** The `Archcheck` job skips
  `archcheck .` for pull requests (`if: github.event_name != 'pull_request'`); on a PR it only runs
  `archcheck --diff origin/master..HEAD`, which printed nothing, is `continue-on-error: true`, and the
  step `Fail if archcheck found a PR regression` therefore never fires. On push the full scan does run
  and **reports 10 violations (Lakos.ChainLength: 2, Lakos.GodHeader: 8)** — then exits 0, because the
  default gate is SF.9 cycles only, and the push diff that would catch new god-headers is also
  `continue-on-error`.
- **Branch protection follows from the decision.** `master` requires four status contexts
  (`clang-format-18`, `Build & test (gcc-13)`, `Build & test (clang-18)`,
  `Release build & test (gcc-13, labs on)`), with `enforce_admins: true`. If no workflow runs on pull
  requests, those checks never report and **no PR can ever merge**, so the required list must be emptied
  in the same change. This is a deliberate policy change by the author, not a workaround to land a
  change: record it in `DECISIONS.md` and amend the AGENTS.md rule that says a PR merges once the
  required checks are green.
- **What catches a broken `master` now.** The push run. It reports after the merge instead of blocking
  it; a red run is fixed by a follow-up PR. That is the author's stated trade: the local script is the
  gate, CI is the monitor.

## Scope

1. `.github/workflows/ci.yml`
   - `on:` becomes `push: branches: [master]` with `paths-ignore: ['**.md']`. No `pull_request`
     trigger, no `schedule`.
   - Delete the pull-request-only steps that become dead: fetch of the base snapshot, the
     `archcheck --diff origin/<base>..HEAD` step, the job-summary publish, the sticky PR comment, and
     `Fail if archcheck found a PR regression`.
   - Archcheck stays in the set: run `archcheck .`, publish its full output into `$GITHUB_STEP_SUMMARY`,
     and **make it gate**. The 10 known findings must be visible and accounted for — a committed
     baseline (`archcheck --save-baseline`, file under `ci/`) with `--baseline` in the run, or the
     `--diff <pre-push-sha>..<sha>` step with `continue-on-error` removed, whichever actually turns a
     new finding into a red run. The executor picks and says which in the ticket comment.
2. Branch protection: empty `required_status_checks.contexts` on `master`; keep `enforce_admins`,
   no force-push, no deletions.
3. `AGENTS.md`: the merge rule becomes "PR, local `scripts/check.sh` green, CI on `master` is a monitor";
   keep "never weaken the protection to land a change" with a pointer to this decision.
4. `DECISIONS.md`: one entry dated 2026-12-14 with the four points above and the branch-protection
   consequence.
5. If the static-analysis job stays in the set unchanged, say so in the entry with its 13-minute cost;
   moving it out is a separate decision (out of scope below).

## Промер (done when)

- A commit touching only `*.md`, pushed to a branch and merged to `master`, starts **no** workflow:
  `gh run list --branch master --limit 3` shows no new run.
- An open pull request with code changes starts **no** workflow, and it merges with the required-check
  list empty (show the merged PR).
- A code push to `master` runs the whole set, archcheck included, and its summary shows the archcheck
  output.
- A planted violation turns the run red: add a header that breaks a rule (or lower a threshold in the
  baseline test), push, and link the red run. Revert after.
- The 10 existing findings are listed in the run summary and in the baseline file; none of them is
  silently dropped.

## Out of scope

ccache, compiling only changed files, splitting static analysis into its own workflow or schedule,
self-hosted runners, a merge queue, and any nightly job (author: no nights). Ticket size rule still
applies: one agent-day.
