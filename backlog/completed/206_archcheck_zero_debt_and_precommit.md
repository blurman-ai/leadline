# 206 — Zero the archcheck physical-design debt and make it a pre-commit gate

- Stage: infrastructure
- Module: BUILD / GATES
- Status: **closed 2026-12-14**
- Size: at most one agent-day
- Depends on: #202 (manual CI and the archcheck baseline)
- Blocks: a clean architecture gate without hidden debt
- Touches: `src/` include structure, `tools/` and `backlog/glm/` include hygiene where they are authored inputs to the scan, `scripts/archcheck_gate.sh` (new), `scripts/hooks/pre-commit`, `scripts/check.sh`, `ci/archcheck-baseline.txt`, `.github/workflows/ci.yml`, `AGENTS.md`, `DECISIONS.md`
- Filed: 2026-12-14

## Goal

Remove the ten physical-design findings hidden by the #202 baseline instead of suppressing them, then wire
archcheck into the local commit path. The scan population is the whole authored tree exactly as `archcheck .`
classifies it: unit tests are already excluded by the tool; `tools/` and `backlog/glm/` are not test code and
must not be hidden by narrowing the scan to `src/`.

Target findings on entry (`archcheck .`, cpparch 0.1.8, same counts as the committed baseline):

- `src/cdt_input.h` fan-in 51
- `src/chart.h` fan-in 84
- `src/dcel.h` fan-in 67
- `src/point.h` fan-in 56
- `src/quantizer.h` fan-in 63
- `src/stage4.h` fan-in 60
- `src/tin_field.h` fan-in 84
- `src/truth_field.h` fan-in 55
- `src/service/service_worker.cpp` include-chain depth 11
- `src/service/worker_main.cpp` include-chain depth 11

## Rules

- Do not hide the findings by narrowing the scan, weakening thresholds, or deleting measured code merely to
  satisfy the metric. Type/algorithm separation and removal of unused or redundant include edges are in scope.
- Preserve behavior. This is physical-design work: no pipeline logic changes.
- If a finding is consciously left, it must remain visible in `ci/archcheck-baseline.txt` with the reason in
  `DECISIONS.md`; the preferred result is an empty baseline.

## Result (2026-12-14)

**The ten findings are gone; the baseline is `{"version": 1, "violations": []}`.** Nine refactor commits, each
behavior-preserving and green on `ctest`. Their hashes are the ones on `master` after the rebase (the branch
was 18 commits behind when the gate was wired; the rebase also needed one line, `#include "chart_reader.h"`
in `tests/local_relax_test.cpp` from #200, which the chart split had made stale — folded into the chart-split
commit):

| Commit | What moved |
|---|---|
| `5ef367b` | passive contour/sounding types out of `contour_extract.h` / `sounding_sample.h` into `contour_types.h` / `sounding.h` |
| `23c8971` | `chart.h` keeps the data; construction and IO split into `chart_ops.h`, `chart_reader.h`, `chart_writer.h` |
| `28cf668` | `stage4.h` keeps the product entry; mesh and sampler split into `stage4_mesh.h`, `stage4_sampler.h` |
| `c58cc97` | `tin_field.h` keeps the field; construction and face helpers split out |
| `023e7ce` | unused include edges dropped tree-wide (no transitively-reached removal) |
| `1acc105` | `dcel.h` keeps half-edge ownership; traversal helpers into `dcel_ops.h` |
| `442f33d` | seabed sampling separated from truth storage (`seabed_sampling.h`) |
| `b064341` | chart reading split from chart writing (`chart_reader.h` / `chart_writer.h`) |
| `08dd83e` | central value types (`point`, `quantizer`, `cdt_input`, `truth_field`) no longer pulled in by unrelated callers (`chart_quantizer.h`) |

The two chain-length findings disappeared with the header splits; nothing was suppressed, renamed away or
narrowed.

**Gate wiring.** `scripts/archcheck_gate.sh` is the gate; `scripts/hooks/pre-commit --staged`,
`scripts/check.sh` and the CI `Archcheck` job all call it. See DECISIONS 2026-12-14 for why it reads the report
instead of the exit code, and why the hook scans the whole tree.

**Промер (the commands, and what they printed):**
- `archcheck .` (cpparch 0.1.8, after the rebase onto master): **no `Lakos.*`, no `SF.*`, no
  `CASE_MISMATCH_INCLUDE`**; 16 advisory `FUNC.COGNITIVE_COMPLEXITY` lines in `tools/` and `backlog/glm/`,
  not part of this ticket.
- `scripts/archcheck_gate.sh`: `archcheck: physical-design GREEN`, exit 0, **0.09 s** for the whole tree and
  **0.45 s** in `--staged` mode (the index materialization costs more than the scan).
- Control case (`/tmp/acgate`: one header included by 55 files, empty baseline): raw
  `archcheck --baseline … .` prints `[Lakos.GodHeader] fan-in 55 exceeds threshold 50` and exits **0**;
  `scripts/archcheck_gate.sh` exits **1**, both in worktree and `--staged` mode; the raw command was run
  first, alone, so the 0 exit is not an artifact of the gate's own invocation.
- Debug build + `ctest --output-on-failure`: 3/3 passed (148 s standalone; 121.6 s inside the final
  `scripts/check.sh`, which is the run quoted below).
- `scripts/check.sh`: `ALL GATES GREEN` — format, cppcheck, lizard, archcheck, Debug build + ctest, clang-tidy
  warnings reported but not gated.

## How it works

`scripts/archcheck_gate.sh` runs archcheck with `--baseline ci/archcheck-baseline.txt` and then greps the
report for `[SF.*]`, `[Lakos.*]`, `[CASE_MISMATCH_INCLUDE]`. Any such line fails the script, because archcheck
itself exits 0 for advisory rules. Binary resolution: `$ARCHCHECK_BIN`, then `archcheck` on `PATH`, then the
local cpparch checkout. `--staged` scans the git index (`git write-tree` + `git archive` into a temp tree), so
the hook judges the commit, not the working tree. The linters stay staged-scope; the architecture scan is
whole-tree by nature — fan-in counts every includer and a chain is a path through the graph. CI runs the same
script against a binary pinned to the same release (v0.1.8), so the two cannot disagree about thresholds.

## How to diagnose

- Gate fails: the report is printed above the failure line — the finding is real, fix the include structure;
  do not edit the baseline (it is meant to stay empty).
- "archcheck: FAILURE — binary not found": set `ARCHCHECK_BIN` or install cpparch; CI uses the pinned v0.1.8
  release asset, so a local cpparch older than that can disagree about thresholds.
- "cannot write the staged index as a tree": an unresolved merge or an index lock; run `git status` first.
- Local vs CI verdict differs: compare `archcheck --version` on both sides (must be 0.1.8).
