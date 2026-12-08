# 161 — One surface-method registry, a frozen product default, and tension reachable from the CLI

- Stage: 4
- Module: INTERPOLATE / BUILD
- Complexity: medium — densify.{h,cpp} (217 lines, 3 build paths), main.cpp cmdDensify, tension_recompute.cpp, crossband_bench variant switch
- Depends on: —
- Blocks: #162, #163, #170, #175
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: src/densify.{h,cpp}, src/main.cpp (cmdDensify only), tests/densify_*, DECISIONS.md (append)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
`leadline densify` selects its surface through one registry (`naive | canonical | strip | tension`), every method is reachable from the CLI with the same flags the viewer and the bench use, and the default changes only through a recorded promotion.

## Why (evidence)
Between 2026-12-01 and 2026-12-07 the product default changed three times (strip default `853f77a` → back to naive `97d51ca` → canonical scheduler `b2f1d95`), #154 then showed the canonical default buys no measurable shape (`sched/coarseonly = 1.0006`), and the most promising surface (`tension_surface`, #158/#159) is reachable only from `tension_viewer_recompute` and lab tools — not from `densify`. Three entry points, three flag dialects.

## Scope
- `enum class SurfaceMethod` + one `buildSurface(chart, method, params)` in `src/densify.{h,cpp}`; naive/canonical/strip/tension become entries, not branches.
- `densify --surface <name>`; keep `--naive`/`--strip` as deprecated aliases for one release.
- Default stays `canonical` until #170 decides; append a DECISIONS entry with the rule *the default changes only with a hold-out gate report + DECISIONS entry* (#166 copies it into CLAUDE.md).
- Out of scope (to stay parallel-safe): `crossband_bench` moves to the registry in #170, the viewer worker in #175.

## Definition of Done
- [ ] `densify --surface tension` output byte-identical to the viewer worker for the same chart/params (test).
- [ ] `--naive` / `--strip` `.iso` byte-identical to the previous binary.
- [ ] ctest green, lint green.

## Rules
Work in branch `t/161-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.
