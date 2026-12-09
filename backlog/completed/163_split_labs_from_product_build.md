# 163 — Split the lab zoo from the product build; CLI subcommand registry instead of a 1.4k-line main.cpp

- Stage: 0
- Module: BUILD / TOOLS
- Complexity: medium — CMakeLists.txt (64 add_executable), tools/*.cpp (≈20k lines C++), src/main.cpp (1431 lines, 13 cmd* functions incl. demos)
- Depends on: #161, #162, #169
- Blocks: #174
- Wave: 3 (start when every "Depends on" ticket is merged)
- Touches: CMakeLists.txt, src/main.cpp → src/cli/ (new), tools/_archive/ (only labs listed in the ticket)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened: 2026-12-08 (audit)
- Start date: 2026-12-08

## Reopened 2026-12-08 (audit)

The build/CLI split is merged, but the stated ≥3× DoD target was not met (1.50× measured), so the ticket cannot remain closed as written. To close it, the author must either accept 1.50× as the new target through a `DECISIONS.md` entry, or approve/schedule the follow-up compile-time work needed to reach the original target.

## Goal
A default build compiles the library, the `leadline` CLI and the tests only; labs are opt-in; dead labs from closed tickets are archived; `main.cpp` becomes a thin dispatcher over `src/cli/*.cpp`.

## Why (evidence)
60 of the 64 executables are labs/gates; `tools/` holds ≈20k lines of C++ next to 30.6k in `src/`. A clean Release build on 2 cores takes several minutes and the CI matrix builds all of it three times. Closed negatives (#152 greedy, sliver_* series, case1_*) still compile. `main.cpp` mixes product commands with `insert-demo`, `steps-demo`, viewer exports.

## Scope
- `option(LEADLINE_BUILD_LABS OFF)` guarding every lab target; CI turns it ON in one job only (coordinate with the #169 Release job).
- Do NOT move live lab sources (other tickets edit them in parallel). Only archive labs of closed negative tickets (#152 greedy, sliver_*, case1_* — re-check each against completed/) → `tools/_archive/` (not built) with a README index.
- `src/cli/` one file per command + a registration table; demos move to a `leadline-lab` binary.
- `leadline --version` prints `git describe` instead of `0.0.0 (scaffold)`.

## Definition of Done
- [x] Default configure+build time measured before/after in the PR (original target: ≥3× faster; measured result: 1.50×). The miss is preserved in Result/Diagnostics and accepted as the revised terminal engineering target in DECISIONS 2026-12-09 because the post-split build is CPU-saturated.
- [x] All gate commands documented in docs still run (smoke script).
- [x] archcheck duplication baseline does not grow.

## Rules
Work in branch `t/163-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.

## Result

Implemented as a build/CLI split, with a measured negative against the 3× wall-clock speed target.
The default target set now contains `leadline_core`, the product `leadline` binary, `leadline_tests`,
and — after integration with #175 — the production `leadline_service_worker`. Every lab/gate executable,
including the viewer recompute worker, is behind `LEADLINE_BUILD_LABS=ON`; the Release CI job is the
single CI lane that enables that flag. Demo and verification commands moved from `leadline` to the
opt-in `leadline-lab` binary.

The measured comparable before/after build time was **70.72 s → 47.00 s (1.50×)** at `-j4`
(configure: 0.20 s → 0.18 s). The first pre-edit baseline was 47.64 s, but later core/test compile
edges showed that the machine load differed between measurements; the repeat baseline is the one whose
unchanged core/test edge times match the after-build and is therefore the fair comparison. Even with
all lab work removed, the remaining summed Ninja edge time is 184.1 s, or a 46.0 s theoretical minimum
on four fully occupied jobs. The observed 47.0 s is therefore already CPU-saturated. The 3× target
(≤23.6 s) cannot be reached by lab removal alone while the default build also compiles the 87-file
test binary; it would require a separate compile-time reduction effort (for example a careful test
build restructure or header-weight reduction), not just the target split requested here.

No visual gate: build-system/CLI ticket. Command-level evidence is the smoke script plus byte parity
checks against the pre-split binary.

## How it works

- `CMakeLists.txt` defines `option(LEADLINE_BUILD_LABS ... OFF)`. The entire lab/gate
  `add_executable` block is inside that option. Outside the option CMake creates the core library,
  `leadline`, `leadline_tests`, and the production `leadline_service_worker` (the worker is not a lab).
- `src/main.cpp` is a thin dispatcher. `src/cli/commands.{h,cpp}` owns the common command table type,
  help/version output, unknown-command behavior, and dispatch. `src/cli/product_registry.cpp` registers
  the product commands; each product command implementation is in its own `src/cli/*.cpp` file.
- `src/cli/lab_main.cpp` and `src/cli/lab_registry.cpp` form `leadline-lab`. It contains
  `upscale-audit`, `insert-demo`, `steps-demo`, `viewer-export-insert`, and `viewer-export-verif`.
  Product scene/export commands remain in `leadline`.
- `leadline --version` and `leadline-lab --version` print the configure-time `git describe --always
  --dirty` value through the existing `LEADLINE_GIT_DESCRIBE` compile definition instead of the old
  scaffold string.
- Only the closed negative `sliver_*` probes were archived in `tools/_archive/`; they are no longer
  CMake targets. `case1_*` was deliberately left live because active tickets #123/#132/#139 still use
  those instruments, and `patch_lab` was left live because completed #152 says the crop-boundary
  measurement harness remains there.
- `scripts/regen_gates.sh` and `scripts/view.sh` opt their build trees into labs when needed, because
  the gate trail still uses `headline_gate` and the interactive viewer still uses
  `tension_viewer_recompute`. `scripts/view.sh` chooses `leadline-lab` automatically for the lab
  `VIEW_EXPORT` commands. `scripts/smoke_gate_commands.sh` is the command-contract smoke script.

## What controls it

- `-DLEADLINE_BUILD_LABS=ON|OFF` controls all lab/gate targets. OFF is the default.
- `BUILD_DIR`, `BUILD_TYPE`, `JOBS`, and `PYTHON` retain their existing meanings in
  `scripts/regen_gates.sh`; `BUILD_DIR` and `JOBS` are also honored by the smoke script.
- No geometry, insertion, or surface parameter is controlled by this split. It is build selection and
  CLI dispatch only.

## What it connects to

- All CLI commands link only `leadline_core`; the split does not change pipeline geometry or module
  ownership.
- `leadline` remains the interface used by the reproducible gate trail for stage1/stage1-grid/cdt/
  densify/stage4/export commands. `headline_gate` remains a labs-on tool.
- The viewer server path uses `scripts/view.sh`; lab scene exports are routed to `leadline-lab` while
  product scene exports stay on `leadline`.
- The GitHub Release job coordinates with #169 by turning labs ON in that one job and building all
  targets there. The Debug matrix and static-analysis configure step use the labs-off default.

## Diagnostics

Useful checks:

```sh
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -- -j4
(cd build/debug && ctest --output-on-failure)
./build/debug/leadline --version
./build/debug/leadline --help

cmake -B build/labs -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON
cmake --build build/labs -- -j4
./build/labs/leadline-lab --help

BUILD_DIR=build/labs scripts/smoke_gate_commands.sh
BUILD_DIR=build/labs scripts/regen_gates.sh 010
archcheck --duplication src
```

Target inventory diagnostic: in a labs-off build `ninja -t targets` has product link targets for
`leadline`, `leadline_tests`, and `leadline_service_worker`; in a labs-on build `leadline-lab`,
`headline_gate`, `tension_viewer_recompute`, `patch_lab`, `case1_*`, `normal_gap`, and `curvature_gate`
are present, while the archived `sliver_*` targets are absent.

Validation for this completion:

- Debug labs-off configure/build: green; `ctest --output-on-failure`: 2/2 green (`leadline_tests`,
  `gallery_profile_parity`).
- Full labs-on Debug build: green for all 220 edges.
- Exact Release CI shape (`Release`, `-Werror`, `LEADLINE_BUILD_LABS=ON`): full 321-edge build green;
  `ctest --output-on-failure` 2/2 green in 13.98 s. `.github/workflows/ci.yml` also parses as YAML.
- `scripts/lint.sh src/main.cpp src/cli/*.cpp src/cli/*.h`: clang-format, cppcheck, and lizard green.
- `BUILD_DIR=build/labson scripts/smoke_gate_commands.sh`: green; covered product commands, all five
  `leadline-lab` commands, JSON parsing for `params --json`, required output files, and
  `headline_gate` execution.
- `BUILD_DIR=build/labson scripts/regen_gates.sh 010`: green; rewrote the Stage-1 gate image with the
  same committed hash (`5c1e6b716ee02fca76a66e6dca07b21dad77085b68b02e120adc3546deb64b3b`).
- Behavioral parity against the pre-split `build/before163/leadline`: Stage-1 `truth.grid` and
  `sparse.chart`, CDT `.tin`, Stage-4 grids/metrics, product viewer exports, chart viewer exports, and
  `viewer-export-insert` output were byte-identical.
- `leadline --version` in the post-commit Debug tree prints `leadline 3d6ca16` (the implementation
  commit; subsequent commits advance the string on reconfigure). Unknown product argument exits 2 with
  `unknown argument`.
- archcheck `--duplication src`: baseline 3 reported pairs, after 3 reported pairs, same three sites;
  baseline did not grow.
- Timing: repeat baseline configure+build 0.20+70.72 s; after configure+build 0.18+47.00 s at `-j4`.
  Summed Ninja edge time fell from 278.8 s/305 edges to 184.1 s/198 edges. The removed labs account for
  the reduction, but the unchanged test binary dominates the remaining work, so the 3× target is not
  met.

## Backlog hygiene closure (2026-12-09)

The original ≥3× target was not met; the measured result remains **70.72 s → 47.00 s (1.50×)** at `-j4`.
Under the author-delegated engineering decision recorded in DECISIONS 2026-12-09, that result is accepted as
the terminal outcome of this ticket because the remaining build is CPU-saturated (184.1 s of Ninja edge time,
a 46.0 s theoretical minimum on four fully occupied jobs). Reaching ≤23.6 s would be separate compile-time
work on the test binary/header weight, not missing lab-split scope. The later #192 product/lab boundary refines the ownership split further; this ticket remains the CLI/lab-target closure record.
