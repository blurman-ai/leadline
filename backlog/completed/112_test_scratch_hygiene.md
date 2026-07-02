# 112 — Test scratch files: write to a temp/build dir, not bare filenames in cwd

- Stage: 0 foundation
- Module: TESTS
- Complexity: quick_win
- Depends on: —
- Blocks: —
- Start date: —
- Status: ✅ DONE 2026-07-02

## Goal
`ctest`/`leadline_tests` run from the repo root litters it with round-trip scratch files and
directories, because several tests open bare relative filenames (resolved against the process cwd,
not the build dir). Running the suite from repo root — the documented way, since `ctest --test-dir`
needs CMake ≥3.20 and the dev box has 3.18 (CLAUDE.md) — leaves these behind every time.

## What to do
Found via `grep` over `tests/*.cpp` (2026-07-02):
- `tests/chart_test.cpp` — `chart_roundtrip.tmp`.
- `tests/real_ingest_test.cpp` — `real_roundtrip.tmp`, `enc_roundtrip.tmp`.
- `tests/viewer_json_test.cpp` — `viewer_js.tmp`, `golden.tmp`.
- `tests/probe_test.cpp` — `probe_null.tmp`, `probe_scene.tmp`, `probe_scene_a.tmp`, `probe_scene_b.tmp`.
- `tests/vtk_export_test.cpp` — `./tin_surface.vtk`, `./sparse.vtk`, `./tin_edges.vtk`.
- `tests/gallery_export_test.cpp` — directories `gallery_test_a`/`_b`/`_c`/`_d` (each with a
  `manifest.js` + `gallery/*.js`/`*.section.txt`).

Fix: write into a per-test-run temp/build directory instead of a bare filename — e.g. a small
shared test helper that returns a scratch path under `${CMAKE_BINARY_DIR}/test_scratch/<name>` (or
`std::filesystem::temp_directory_path()` if the harness has no build-dir handle), created if missing.
Swap the bare-filename literals above for calls through that helper. Keep it one small helper, not a
new abstraction layer — these are all "write, read back, compare" round-trip tests.

## Acceptance (DoD)
- Fresh checkout, run `ctest --output-on-failure` from the repo root: no new files/directories appear
  under repo root afterward (`git status --short` clean of test scratch).
- All existing round-trip/determinism assertions in the six files above still pass unchanged in
  substance (same compare-after-reread checks, just against the new path).
- `.gitignore` patterns for these files (`*.tmp`, `*.vtk`, `gallery_test_*/`, `/Testing/`) can stay —
  harmless belt-and-suspenders even once tests stop writing to cwd — but are no longer load-bearing
  for keeping the working tree clean.

## How it works (done 2026-07-02)

- **Shared helper** [`tests/test_scratch.h`](../../tests/test_scratch.h): `lltest::scratchPath(name)`
  returns `<scratch-root>/name`; `scratchDir(name)` returns a created subdir (for tools that write into
  an existing directory, e.g. the VTK bundle). Root = `LEADLINE_TEST_SCRATCH_DIR` (a compile define),
  falling back to `/tmp/leadline_test_scratch` when unset. Directory creation reuses the existing
  `leadline::makeDirs` (`src/io_util.h`, `mkdir -p`, no `std::filesystem` — gcc 8.3 on the box) rather
  than adding a second copy — one shared helper, not a new abstraction layer.
- **Build wiring** (`CMakeLists.txt`): `LEADLINE_TEST_SCRATCH_DIR="${CMAKE_BINARY_DIR}/test_scratch"`
  added next to the existing `LEADLINE_FIXTURES_DIR` define, so scratch lands under `build/<cfg>/test_scratch/`.
- **Call sites converted** (bare literals → `scratchPath`/`scratchDir`): `chart_test.cpp`,
  `real_ingest_test.cpp` (×2), `viewer_json_test.cpp` (viewer_js/golden), `probe_test.cpp` (×2),
  `vtk_export_test.cpp` (VTK bundle dir ×2), `gallery_export_test.cpp` (gallery_test_a..d). The
  round-trip/determinism assertions are unchanged in substance — they compare against the new path.

## Verified

- `./build/debug/leadline_tests` run **from the repo root**: `308 test(s), 0 failed` and
  `git status --short` shows **no new files/directories** under the repo root afterward.
- Scratch now materializes under `build/debug/test_scratch/` (`*.tmp`, `vtk/`, `gallery_test_*`).

## Diagnose

- Litter reappears in repo root → a new test opened a bare relative filename; route it through
  `lltest::scratchPath(...)` / `scratchDir(...)`.
- Scratch lands in `/tmp` instead of the build dir → the `LEADLINE_TEST_SCRATCH_DIR` define is missing
  (stale CMake cache); reconfigure.
