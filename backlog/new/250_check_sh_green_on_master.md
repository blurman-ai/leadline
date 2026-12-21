# 250 — `scripts/check.sh` green on master: lint and archcheck

- Stage: engineering hygiene
- Module: `scripts/lint.sh`, `tests/sliver_test.cpp`, includers of `src/quantizer.h` / `src/cdt_input.h`, `ci/archcheck-baseline.txt`
- Depends on: —
- Complexity: medium
- Touches: `scripts/lint.sh`, `tests/sliver_test.cpp`, includers of `quantizer.h` / `cdt_input.h` (see `scripts/archcheck_gate.sh --verbose`), possibly `ci/archcheck-baseline.txt` and `docs/ENGINEERING.md`

## Why

`scripts/check.sh` is the delivery gate (AGENTS.md, ENGINEERING.md), and on `master` it is red for
reasons unrelated to any change under review. Found in the 2026-12-21 review of that day's commits.

1. **archcheck fails on every index.** `scripts/archcheck_gate.sh` on `master`:

   ```
   src/cdt_input.h: [Lakos.GodHeader] fan-in 52 exceeds threshold 50
   src/quantizer.h: [Lakos.GodHeader] fan-in 52 exceeds threshold 50
   archcheck: FAILURE — physical-design finding outside ci/archcheck-baseline.txt
   ```

   The pre-commit hook scans the whole index, so every commit fails whatever it stages, and agents
   commit with `--no-verify`. That also skips the staged lint and the `commit-msg` checks:
   `a3a3c8c` says so explicitly, and `1ab85b3` (no `#242` in the message) passed a hook that would
   have rejected it. The fan-in crossed 50 on 2026-12-21 with new includers from #241
   (`tools/product_perf_gate.cpp`, `tests/product_e2e_test.cpp`) and #173 (`src/routing/`).
2. **lizard is not installed on Legion, and the lint gate reports OK anyway.** `scripts/lint.sh`
   runs `lizard … 2>&1` and only greps for `warning:`/`!!!`; here it prints
   `scripts/lint.sh: line 64: lizard: command not found` followed by `lizard: OK`. The CCN ≤ 15 /
   nloc ≤ 30 / args ≤ 5 rule has not been checked on this host.
3. **The tree-wide format check is red on one file:** `tests/sliver_test.cpp:343-345` (trailing
   comments aligned against clang-format; last change `514f3c1`, 2026-12-14).

The 28 `FUNC.COGNITIVE_COMPLEXITY` findings in the archcheck report are advisory and not gated;
they are out of scope.

## Work

1. **archcheck.** List the includers of both headers (`--verbose`) and move those that need only a
   type name or one helper to a forward declaration or a narrower header. Bring both fan-ins to
   ≤ 50 without behaviour change. Only if that is not reasonable, add the two entries to
   `ci/archcheck-baseline.txt` with the author's sign-off in `DECISIONS.md`, as for the five
   headers already there.
2. **Missing tools fail.** In `lint.sh`, a missing `lizard`, `clang-format` or `cppcheck` is a FAIL
   with an install hint, not a pass.
3. **lizard.** Install it on Legion (`pipx install lizard` or the project's chosen route) and run
   `scripts/lint.sh` over the whole tree. Fix what it reports; if the list is long, fix the files
   changed since the rule was set and record the rest here with the author's decision, never a
   silent exclusion.
4. **Format.** `clang-format -i --lines=343:345 tests/sliver_test.cpp`.

## Definition of Done

- [ ] `scripts/check.sh` prints `ALL GATES GREEN` on `master`.
- [ ] `scripts/archcheck_gate.sh --staged` is GREEN, so a commit on a clean `master` passes pre-commit without `--no-verify`.
- [ ] With `lizard` absent from `PATH`, `scripts/lint.sh src/point.h` fails and names the missing tool.
- [ ] `ctest` green; no output change (`product_e2e_test` determinism holds).
