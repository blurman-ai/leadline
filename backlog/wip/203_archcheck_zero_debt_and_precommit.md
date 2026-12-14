# 203 — Zero the archcheck physical-design debt and make it a pre-commit gate

- Stage: infrastructure
- Module: BUILD / GATES
- Size: at most one agent-day
- Depends on: #202 (manual CI and the archcheck baseline)
- Blocks: a clean architecture gate without hidden debt
- Touches: `src/` include structure, `tools/` and `backlog/glm/` include hygiene where they are authored inputs to the scan, `scripts/hooks/pre-commit`, `scripts/check.sh`, `ci/archcheck-baseline.txt`, `.github/workflows/ci.yml`, `AGENTS.md`, `DECISIONS.md`
- Start date: 2026-12-14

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

## Промер (done when)

- `archcheck .` prints no `Lakos.GodHeader` or `Lakos.ChainLength` violations for the ten files above.
- `archcheck --baseline ci/archcheck-baseline.txt .` exits 0 and the baseline contains only consciously
  remaining findings (ideally an empty violations array).
- `scripts/hooks/pre-commit` runs archcheck when the scan is fast enough; otherwise `scripts/check.sh` does,
  with the measured reason recorded.
- Debug build and `ctest --output-on-failure` are green after the refactor.
- `scripts/check.sh` is green before the push.
