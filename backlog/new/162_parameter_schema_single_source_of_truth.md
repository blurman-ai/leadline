# 162 — Parameter schema as the single source of truth (C++ → JSON), stamped into every output

- Stage: 4
- Module: INTERPOLATE / EXPORT / VIEWER
- Complexity: medium — TensionSurfaceParams, DensifyParams, InsertScheduler params, viewer.js DEFAULT_PARAMS/OLD_S25_PARAMS, tension_viewer_recompute arg parsing
- Depends on: #161
- Blocks: #163, #170, #171, #175, #176, #178, #186
- Wave: 2 (start when every "Depends on" ticket is merged)
- Touches: src/params/ (new), src/interpolate/tension_surface.h, src/export/*json*, src/densify.cpp (.iso header), src/main.cpp (param parsing), tools/tension_viewer_recompute.cpp, tools/viewer/viewer.js
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
Every generation knob is declared once in C++ (name, type, range, default, unit, one-line meaning, citation key) and exported as a JSON schema that the CLI, the bench, the viewer and the future web client all consume.

## Why (evidence)
`tools/viewer/viewer.js` hard-codes `DEFAULT_PARAMS` and `OLD_S25_PARAMS` that duplicate `TensionSurfaceParams` defaults; `tension_viewer_recompute.cpp` hand-parses JSON keys. The first default change in C++ silently desynchronises the UI. Outputs also carry no record of which params and which code produced them, which breaks the reproducibility goal (CLAUDE.md: same chart + params → byte-identical).

## Scope
- `src/params/param_schema.{h,cpp}`: a static table per method; `leadline params --json` prints it.
- CLI/worker parse params through the table (unknown key = error, out-of-range = error).
- Every output (`.iso`, scene JSON, bench TSV) gets a header with `method`, canonical params hash, `git describe`.
- Viewer builds the knob panel from the schema; delete the JS constants.

## Definition of Done
- [ ] Changing a default in C++ changes the viewer slider default with no JS edit (demonstrated in the PR).
- [ ] Round-trip test: schema → params → hash stable across runs.
- [ ] `.iso` header carries method + params hash + version.

## Rules
Work in branch `t/162-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
