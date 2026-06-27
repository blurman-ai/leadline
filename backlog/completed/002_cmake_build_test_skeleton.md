# 002 — CMake + build/test skeleton

- Stage: 0 (foundation)
- Module: BUILD
- Complexity: quick_win
- Depends on: —
- Blocks: 003, 004, 005, 006, 007, 008, 010

## Goal

Minimal C++20 build on CMake (Ninja) with green `ctest`, so subsequent modules
and their tests can be linked with one line.

## What to do

- `CMakeLists.txt`: C++20, warnings (`-Wall -Wextra`), Debug target by default.
- Skeleton: `src/` (library `leadline_core` + binary), `tests/` using chosen
  framework (Catch2 v3 via FetchContent — record in THIRD_PARTY).
- One trivial test (`2+2`) — green, to verify `ctest` wiring.
- Update command section in CLAUDE.md if actual commands differ from expected.

## Acceptance (DoD)

- `cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug` — success.
- `cd build/debug && ctest --output-on-failure` — 1/1 passed.
- Binary runs (`--version` or similar).

## Public sources

— (infrastructure).

## Clean-room notes

Standard tools only; dependencies — permissive, no CGAL (CLAUDE.md §4).

---

## Result (completed 2026-06-19)
- **Implemented:** CMakeLists.txt (C++20→c++2a, Ninja, Debug by default, `-Wall -Wextra`, `compile_commands.json`), binary `leadline`, lib `leadline_core`, test target `leadline_tests` with custom harness.
- **How it works:** single root CMakeLists; new test = file in `tests/` + line in `add_executable`.
- **Verified:** build green; `ctest` 1/1; `leadline --version`/`--help`; unknown → exit 2.
- **Diagnostics:** `ctest --test-dir` requires CMake ≥3.20 — on Astra (3.18) run from `build/debug`.
