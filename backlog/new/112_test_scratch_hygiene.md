# 112 — Test scratch files: write to a temp/build dir, not bare filenames in cwd

- Stage: 0 foundation
- Module: TESTS
- Complexity: quick_win
- Depends on: —
- Blocks: —
- Start date: —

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
