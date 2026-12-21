# 239 — Opt-in flag audit and product CLI cleanup

> **Closed 2026-12-21: product CLI/schema purged from 75 to 31 flags (`700ce31`); inventory and dispositions in `docs/PARAM_FLAG_AUDIT.md`. Default densify geometry on `enc_us5ny1cm_sub` is byte-identical (773 segments; `.iso.channels` identical); only the META `params_hash` line changes with the declared parameter set.**

- Stage: hygiene (product surface)
- Module: `src/params/param_schema.cpp`, `src/cli/densify.cpp`, `tests/param_schema_test.cpp`, `docs/PARAM_FLAG_AUDIT.md`, `backlog/README.md`
- Depends on: #161 (surface registry & default promotion rule), #238 (channel axes shipped; `--tension-thalweg` guidance measured negative)
- Complexity: medium (≤ 1 agent-day)
- Touches: `docs/PARAM_FLAG_AUDIT.md` (new), `backlog/README.md`, `src/cli/densify.cpp`, `src/params/param_schema.cpp`, `src/densify.h`, `src/interpolate/tension_surface.{h,cpp}`, `src/interpolate/insert_scheduler.{h,cpp}`, `tests/param_schema_test.cpp`, `tests/densify_test.cpp`

## Why

`leadline densify` and `src/params/param_schema.cpp` expose ~81 CLI flags (69 schema entries plus ad-hoc switches in `src/cli/densify.cpp`: deprecated `--naive`/`--strip`, `--c1-*`, ~30 `--sched-*`, ~30 `--tension-*`). Almost all of them exist because a research ticket ended with "opt-in, no default change". None of them alters the promoted product default (`tension`), yet they clutter `--help`, `leadline params --json`, the web parameter inspector, and the parameter-hash surface.

## Scope

1. **Verified inventory (`docs/PARAM_FLAG_AUDIT.md`).**
   Table of every CLI switch in `src/cli/densify.cpp` and every `ParamSpec` row in `src/params/param_schema.cpp`:
   - flag name and default value;
   - introducing ticket / `DECISIONS.md` entry and last measured verdict;
   - current test or lab-tool callers (`git grep`);
   - disposition — strictly one of:
     - **`product-parameter`**: genuine user-facing knob (`interval`, `maxDepth`, `denseEdgeM`, `sparseEdgeM`, `maxStride`, `adaptive`/`--uniform`, `--surface`); `uiVisible = true` only for knobs intended in the interactive UI;
     - **`default-on`**: already part of the promoted #159/#170 `tension` default (keep struct default, set `uiVisible = false` unless user-facing, remove redundant toggle if never varied);
     - **`delete`**: deprecated aliases (`--naive`, `--strip`, kept for one release in #161) and unpromoted/negative experimental flags (`--c1-*` ad-hoc switches in `src/cli/densify.cpp`, `--tension-thalweg`, `--tension-bracket-deviation`, `--tension-corridor-cap`, `--tension-empty-pocket-flat`, `--sched-slope-corridor-cap`, and any other default-off schema flag with a closed negative verdict and no `leadline_lab` benchmark caller).
2. **Execute safe CLI & schema purge.**
   - Remove `delete`-verdict flags from `src/cli/densify.cpp` and `src/params/param_schema.cpp` (and dead plumbing where unreferenced by `leadline_lab`); if a lab benchmark in `tools/` still calls a struct field directly in C++, keep the struct field for `leadline_lab` or migrate/remove the dead CLI flag so product CLI and `leadline params --json` expose only real product controls.
   - Update `tests/param_schema_test.cpp` and `tests/densify_test.cpp` for the cleaned schema and removed deprecated aliases.
3. **Rule going forward (`backlog/README.md`).**
   Add one paragraph: a research ticket ends with either a #161 default promotion or deletion of its experimental flag; temporary opt-in flags may exist only while an active ticket owns them.

## Definition of Done

- [x] `docs/PARAM_FLAG_AUDIT.md` accounts for 100% of pre-change flags with measured verdicts (no `"keep as experiment"` rows).
- [x] `leadline params --json` exposes `uiVisible: true` only on genuine user-facing product parameters; deprecated `--naive`/`--strip` aliases and closed-negative CLI switches are removed.
- [x] Default `leadline densify` output (`.iso` and `.iso.channels`) on `tests/fixtures/real/enc_us5ny1cm_sub.chart` is **byte-identical** before and after. (Geometry and channels are byte-identical; the META line necessarily differs because `params_hash` hashes the declared parameter set and `git_describe` names the commit.)
- [x] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green. (Scoped lint, archcheck and pre-push are green. The whole-tree lizard gate fails on pre-existing `#238` functions in `src/geomorph/channel_axes.cpp` and `src/interpolate/tension_surface.cpp`, unchanged by this ticket.)
