# 162 — Parameter schema as the single source of truth (C++ → JSON), stamped into every output

- Stage: 4
- Module: INTERPOLATE / EXPORT / VIEWER
- Complexity: medium — TensionSurfaceParams, DensifyParams, InsertScheduler params, viewer.js DEFAULT_PARAMS/OLD_S25_PARAMS, tension_viewer_recompute arg parsing
- Depends on: #161
- Blocks: #163, #170, #171, #175, #176, #178, #186
- Wave: 2 (start when every "Depends on" ticket is merged)
- Touches: src/params/ (new), src/interpolate/tension_surface.h, src/export/*json*, src/densify.cpp (.iso header), src/main.cpp (param parsing), tools/tension_viewer_recompute.cpp, tools/viewer/viewer.js
- Executor: agent
- Start date: 2026-12-08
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
- [x] Changing a default in C++ changes the viewer slider default with no JS edit (demonstrated in the PR).
- [x] Round-trip test: schema → params → hash stable across runs.
- [x] `.iso` header carries method + params hash + version.

## Rules
Work in branch `t/162-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.


---

## How it works

`src/params/param_schema.{h,cpp}` owns the machine-readable parameter table. Each `ParamSpec` declares
the canonical key, CLI spelling, type, group (`densify`, `scheduler`, `tension`), validation range, unit,
one-line meaning, citation key, and optional viewer-control range. Defaults are **not** repeated in the
table: the schema reads them from the default-constructed parameter structs through `offsetof`, so the C++
struct remains the only default-bearing source. `leadline params --json` exports the table as
`schema_version=1` JSON.

All product parsing goes through the same table:

- CLI flags use `applySurfaceCliParam`; numeric flags consume one value, boolean flags use positive or
  `--no-...` spellings, unknown flags stay unknown, malformed numbers are rejected, and values outside the
  declared validation range are errors.
- JSON worker input uses `applyParamsJson`; unknown object keys and wrong JSON types throw before any
  geometry runs.
- Canonical serialization sorts keys inside each group and writes booleans/integers/doubles in a fixed
  representation. `canonicalSurfaceParamsHash` is FNV-1a64 over that canonical JSON. Method-dependent
  canonical JSON includes only the parameter groups consumed by that method.

`OutputProvenance` (`src/params/provenance.h`) is the small stamped record: surface method, canonical
params hash, and `git describe`. `leadline densify` writes it as the second `.iso` line:

```text
META method=<method> params_hash=<16 hex> git_describe=<describe>
```

The recompute response carries the same fields in its top-level `provenance` object and inside the serialized `scene.provenance` object, and cross-band
`--records` TSV writes them as a `# method=... params_hash=... git_describe=...` header before the TSV
column row.

The viewer no longer owns parameter knowledge. `tools/viewer/serve.py` serves `/schema` by running
`<build>/leadline params --json`; `tools/viewer/viewer.js` fetches it, initializes every tension knob from
schema defaults, creates sliders/checkboxes only for entries with a `ui` block, and posts the resulting
values back to `/recompute`. `DEFAULT_PARAMS` and `OLD_S25_PARAMS` are deleted.

## What controls it

- Schema and defaults: the fields of `DensifyParams`, `SchedulerParams`, and `TensionSurfaceParams`;
  metadata/ranges in `src/params/param_schema.cpp`.
- CLI inspection: `leadline params --json`.
- `densify` positionals still mean `[interval] [maxDepth]`; named forms include `--densify-interval`,
  `--densify-max-depth`, `--densify-dense-edge`, `--densify-sparse-edge`, `--densify-max-stride`, and
  `--densify-adaptive` / `--no-densify-adaptive` (`--uniform` remains the legacy spelling).
- Scheduler flags use the `--sched-*` spellings in the schema and now apply to the `canonical` product
  surface as well as the bench.
- Tension flags use the existing `--tension-*` spellings. Legacy `--tension-no-depare` remains accepted as
  an alias for the negative boolean form.
- Viewer build directory defaults to `build_rel`; set `LEADLINE_BUILD_DIR=build/debug` when serving a
  debug build.

## What it connects to

- `src/main.cpp` `cmdDensify` parses positionals and flags through the schema and stamps the `.iso` it
  writes. `cmdParams` exports the schema.
- `src/densify.{h,cpp}` moves adaptive slicing into `DensifyParams`, adds `SchedulerParams` to
  `SurfaceParams`, and passes scheduler params into the canonical build.
- `tools/tension_viewer_recompute.cpp` parses worker JSON and CLI tension flags through the schema;
  `src/export/tension_recompute.cpp` stamps recompute provenance.
- `tools/crossband_bench.cpp` parses schema-owned scheduler/tension flags through the schema and stamps
  per-sounding records.
- `tools/viewer/serve.py` + `tools/viewer/viewer.js` are the schema consumer pair for interactive knobs.
- `tools/render_stage3.py` and `tools/render_synthetic_sections.py` skip the optional `.iso` `META` line;
  older readers needed that small compatibility update because the iso token stream is positional.

## Diagnostics

- Round-trip/golden hash tests: `param_schema_round_trip_hash_is_stable` parses exported schema JSON back
  into params and pins canonical default hashes `b51139895cd46208` (`canonical`) and
  `1f8eaa33206c2039` (`tension`).
- Validation tests: `param_schema_rejects_unknown_malformed_and_out_of_range_values` and
  `param_schema_cli_parser_consumes_values_and_negative_booleans`.
- `.iso` provenance unit test: `param_schema_iso_header_carries_method_hash_and_version`.
- C++-only default-change demonstration: temporarily changing `TensionSurfaceParams::tensionScale` from
  `2.5` to `2.7` changed the `leadline params --json` default (the exact payload `/schema` serves) to `2.7` with no JS edit;
  `viewer.js` contains neither `DEFAULT_PARAMS` nor a hard-coded `tensionScale: 2.5`. The header was then
  restored and the schema read `2.5` again.
- Live schema endpoint evidence with `LEADLINE_BUILD_DIR=build/debug`: `/schema` returned 19 tension
  entries and visible defaults `{depthPower: 1, adaptiveDepthPower: true, fcNormalWeight: 4,
  navierContours: true, anisoGain: 1, planCurvGain: -0.5, tensionScale: 2.5, bankWeight: 0,
  thalwegWeight: 0}`.
- `.iso` smoke on `tests/fixtures/real/enc_us5ny1cm_sub.chart`: second line `META method=canonical
  params_hash=b51139895cd46208 git_describe=d7842d9-dirty`; 14 levels / 62 segments, invariants
  `dangling_interior_ends=0 isobath_on_land=0`. Both updated Python iso readers consumed 14 levels.
- Recompute worker smoke (`us5ny1cm`) returned provenance `{method: tension,
  params_hash: beb783257c655bd2, git_describe: <build describe>}` both at the response top level and inside
  `scene.provenance`; an unknown nested parameter
  returns `{"error":"unknown tension parameter: unknown"}`.
- Cross-band records smoke (`US3EC08M -> US5BALAD`, naive) wrote first TSV line `# method=naive
  params_hash=81ae743c04e03b9f git_describe=d7842d9-dirty`; out-of-range schema input exits with usage
  status 2.
- Validation before closing: Debug build green; `(cd build/debug && ctest --output-on-failure)` passed
  2/2 tests; `scripts/lint.sh` on the changed `src/`/`tests/` C++ files passed clang-format, cppcheck,
  and lizard. `node --check tools/viewer/viewer.js` and `python3 -m py_compile` on the changed Python
  files passed.
- No new visual gate image is attached: this ticket changes parameter plumbing/serialization, not
  geometry or rendering output beyond metadata lines.
