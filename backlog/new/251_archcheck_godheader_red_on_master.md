# 251 — archcheck is red on master: `quantizer.h` and `cdt_input.h` fan-in 52 > 50

- Stage: engineering hygiene
- Module: `src/quantizer.h`, `src/cdt_input.h` and their includers; `ci/archcheck-baseline.txt`
- Depends on: —
- Complexity: medium
- Touches: includers of `quantizer.h` / `cdt_input.h` (see `scripts/archcheck_gate.sh --verbose`), possibly `ci/archcheck-baseline.txt`

## Why

`scripts/archcheck_gate.sh` fails on `master` (`33c4b43`) with two findings outside the baseline:

```
src/cdt_input.h: [Lakos.GodHeader] fan-in 52 exceeds threshold 50
src/quantizer.h: [Lakos.GodHeader] fan-in 52 exceeds threshold 50
archcheck: FAILURE — physical-design finding outside ci/archcheck-baseline.txt
```

The gate scans the whole index, so **every** commit's pre-commit hook fails, whatever it stages.
Agents then commit with `--no-verify`, which also skips the staged lint: `a3a3c8c` says so
explicitly, and `1ab85b3` (no `#242` in the message) passed a hook that would have rejected it.
The fan-in crossed 50 on 2026-12-21: new includers came with #241 (`tools/product_perf_gate.cpp`,
`tests/product_e2e_test.cpp`) and #173 (`src/routing/`).

The 28 `FUNC.COGNITIVE_COMPLEXITY` findings in the same report are advisory and not gated; they
are out of scope here.

## Work

1. List the includers of both headers (`--verbose`) and find those that need only a type name or
   a narrower header (forward declarations of `Quantizer`/`CdtInput`, `chart_quantizer.h`, a
   smaller header for one helper). Bring both fan-ins to ≤ 50 without behaviour change.
2. Only if that is not reasonable: add the two entries to `ci/archcheck-baseline.txt` with the
   author's sign-off in `DECISIONS.md`, as was done for the five headers already there.

## Definition of Done

- [ ] `scripts/archcheck_gate.sh` and `scripts/archcheck_gate.sh --staged` are GREEN on `master`.
- [ ] `ctest` green; no output change (`product_e2e_test` determinism holds).
- [ ] A commit on a clean `master` passes pre-commit without `--no-verify`.
