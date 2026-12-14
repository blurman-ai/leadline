# 202 — CI scope: manual-only runs with a gating archcheck; PRs and markdown run nothing

- Stage: infrastructure
- Module: CI / GATES
- Status: **closed 2026-12-14**
- Size: at most one agent-day
- Depends on: —
- Touches: `.github/workflows/ci.yml`, `ci/archcheck-baseline.txt` (new), `AGENTS.md`, `DECISIONS.md`,
  branch protection on `master`
- Filed: 2026-12-14, author's decision

## Decision (author, 2026-12-14)

1. **Markdown-only changes run no checks, anywhere.**
2. **Pull requests run no checks.** The gate is the local `scripts/check.sh` and the git hooks.
3. **The set runs only on manual `workflow_dispatch`**, and it **includes archcheck**, which must
   actually gate. Nothing runs on a push either: per-commit CI burns minutes for nothing.
4. **No scheduled or nightly runs.**

## Why

- **The toll was fixed and large.** A full run was 8 jobs, 13–14 min wall (run `49259540223`,
  09:56:36 → 10:09:55), of which static analysis was 13 min. Nothing in the pipeline looked at the size
  of the change: PR #12 touched three markdown files and paid the whole matrix.
- **Serial merges cancelled each other.** Merging PRs back to back started one master run per merge and
  `concurrency.cancel-in-progress` killed the previous one.
- **Archcheck did not gate, and was dead on PRs.** The job skipped `archcheck .` for pull requests
  (`if: github.event_name != 'pull_request'`); on a PR it only ran `archcheck --diff origin/master..HEAD`,
  which printed nothing, sat on `continue-on-error: true`, so `Fail if archcheck found a PR regression`
  never fired. On push the scan did run and reported **10 violations (Lakos.ChainLength 2,
  Lakos.GodHeader 8)** — then exited 0, because the default gate is SF.9 cycles only.

## How it works

`ci.yml` keeps one trigger, `workflow_dispatch`. Inside that run:

- **Archcheck, two hard commands.** `archcheck --baseline ci/archcheck-baseline.txt .` — the ten findings
  the tree carried on 2026-12-14 are named in the committed baseline and reported as suppressed, so a new
  cycle still fails. `archcheck --diff <pre-image>..<sha>` — gates new and grown cycles and new
  god-headers, which the baseline cannot see because a fresh violation of an advisory rule is still
  advisory to a plain scan. Both outputs go to the run summary, so the baseline never hides debt.
- The other jobs (format, three build/test lanes, release with labs, static analysis, coverage) are
  unchanged; they simply run only when a human asks for them.
- **Branch protection:** the four required status checks were removed, since with no workflow on PRs and
  pushes they could never report and no PR could merge. `enforce_admins`, the ban on force-pushes and the
  ban on branch deletion stay. **Consequence: nothing on GitHub stops a direct push to `master`.** The PR
  rule and the green local check are conventions the agent keeps; AGENTS.md says so in those words.

## Diagnostics

- `yaml.safe_load` accepts duplicate keys, `actionlint` does not. The first version of this change spliced
  the archcheck job in front of `coverage:` and left the marker line, so `jobs.coverage` appeared twice and
  GitHub rejected the whole file: runs `79eaaab` and `a8e8fdb` have **zero jobs**, and the #198 merge was
  never checked for that reason. Fixed in `9790894`; `actionlint` now reports no syntax errors on the file.
- The gate was proved locally with the same binary (`archcheck 0.1.1`) and the same commands:
  `--baseline` → exit 0 with 10 suppressed; a two-header cycle → `[SF.9] cycle`, exit 1; `--diff` over a
  new god-header → `new_god_headers (gating): ! src/god.h`, `gate: fail`, exit 1.
- A live red run was not produced on purpose: it would need a real violating commit on `master`, and the
  run is manual now, so the local proof above is the record.

## Known gap

- The ten baseline findings stay as debt: eight god-headers (`chart.h` fan-in 84, `tin_field.h` 84,
  `dcel.h` 67, `quantizer.h` 63, `stage4.h` 60, `point.h` 56, `truth_field.h` 55, `cdt_input.h` 51) and two
  include chains of depth 11. They are listed in `ci/archcheck-baseline.txt`; splitting them is separate
  work, not this ticket.
- Static analysis stays in the manual set at ~13 min. Moving it out was left out of scope.
