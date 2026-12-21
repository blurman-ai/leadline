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

- [x] `scripts/check.sh` prints `ALL GATES GREEN` on `master`.
- [x] `scripts/archcheck_gate.sh --staged` is GREEN, so a commit on a clean `master` passes pre-commit without `--no-verify`.
- [x] With `lizard` absent from `PATH`, `scripts/lint.sh src/point.h` fails and names the missing tool.
- [x] `ctest` green; no output change (`product_e2e_test` determinism holds).

## Outcome

- **archcheck.** Forward declarations instead of full includes in headers that only name a type:
  `contour_morph.h` and `sounding_constraint.h` (`Quantizer`), `insert_sink.h` and
  `insert_generators.h` (`CdtInput`). The `.cpp` files that use the full type include it directly.
  Both fan-ins are now ≤ 50; `ci/archcheck-baseline.txt` is unchanged.
- **Missing tools.** `scripts/lint.sh` now fails with an install hint when `clang-format`,
  `cppcheck` or `lizard` is absent; `PATH=/usr/bin:/bin scripts/lint.sh src/point.h` exits 1 and
  prints `lizard: FAIL (lizard not found; install it, e.g. pipx install lizard)`.
- **lizard.** `lizard 1.26.1` installed in `~/.local/bin`. The whole `src/` tree is clean at
  CCN ≤ 15, nloc ≤ 30, args ≤ 5: `channel_axes.cpp` (19 functions), `channel_axes_chart.cpp`,
  `tension_surface.cpp` and `cli/route.cpp` were split into named helpers with parameter
  structs; no behaviour changed.
- **Format.** `tests/sliver_test.cpp` was already clean at `clang-format 18.1.8`; no edit needed.
- **No output change.** Before the refactor I saved `densify ... --surface tension` output for
  `GR4APP12` and `US3EC08M`; afterwards both `.iso` and `.iso.channels` are byte-identical
  (`sha256 02a10163…` and `8e00735e…`). `ctest` 3/3 passed.
- Reproduce: `scripts/check.sh`; `PATH=/usr/bin:/bin scripts/lint.sh src/point.h`;
  `scripts/archcheck_gate.sh --staged`.
