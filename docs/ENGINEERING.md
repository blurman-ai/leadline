# Engineering reference

## Design

- Read each file in full before a substantive edit. Search shared headers before adding helpers.
  Prefer deleting unnecessary code. Fix duplication, errors, dead code and formatting in scope.
- Keep each responsibility in a header and implementation pair. Extend operators, validation
  metrics and contour branches through their interfaces. Keep predicates, CDT and DCEL independent.
  CMakeLists.txt defines the product/lab boundary. Keep the package name out of logic.
- Use concrete implementations until a second case warrants generalization. Avoid speculative
  frameworks, empty wrappers and defensive branches without a known failure.
- Preserve deterministic output including mesh and metrics. Avoid clock, random or hash iteration
  order dependencies. Identify every invariant a guard protects before removing it.
- Keep refactoring separate from feature work. Understand the code and start with passing tests.
- Per commit, add at most 50 lines excluding tests and fixtures, two files and one class.
  New abstractions require an explicit request. Split larger changes and review between commits.

## C++

- Target the C++20 subset available on g++ 8.3 and clang 11. Avoid concepts, ranges and std::span.
  Use RAII, standard containers, string_view, optional, variant, constexpr, nodiscard and noexcept
  where appropriate. Prefer the non-virtual interface pattern for virtual dispatch.
- Follow LLVM with Allman braces, two spaces, 120 columns, UTF-8 without BOM and LF. Use .clang-format.
  Keep headers self-contained with #pragma once, one public type per file, no using namespace or
  anonymous namespaces in headers. Omit commented-out code and comments that repeat the code.
- Use lower_snake_case namespaces, PascalCase types and template parameters, lowerCamelCase
  functions, parameters and locals, trailing underscores on class fields, kPascalCase constants
  and UPPER_SNAKE_CASE macros. Avoid I prefixes on interfaces and T prefixes on type parameters.
- Use struct for passive public data, class for invariants, enum class with explicit underlying type.
  Limits are 30 lines per function, 300 per class, four parameters, three nesting levels and CCN 15.

## Build and test

```sh
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
(cd build/debug && ctest --output-on-failure)   # cases run in parallel; `leadline_tests` alone is serial
./build/debug/leadline --version
```

For a quick edit loop build with `-DCMAKE_CXX_FLAGS_DEBUG=-O1 -DLEADLINE_PCH=ON`: same compile time as `-O0`,
asserts on, much faster cases. `pre-push` uses `-O1` in `build/check` without the precompiled header, because
that header hides a missing `#include`.

Use LL_TEST in tests/*_test.cpp and commit small deterministic cases in tests/fixtures/.
Keep bulk inputs in ignored data/ and document sources in [DATA_SOURCES.md](DATA_SOURCES.md).
Use analytic fixtures for offline development. Run scripts/check.sh before delivery.
Every commit message names its task (`#NNN`, or `task-NNN` for a task that has no tracker
issue) and is signed by the agent that wrote it, in its own words:
`Co-Authored-By: <tool and model with version> <address>`, e.g. `Claude Opus 5.5 <noreply@anthropic.com>`,
`OpenCode SubQ Savant 1.4 <agent@localhost>`, `DeepSeek V4 <noreply@deepseek.com>`. The model knows its
name; a clone-wide setting does not, so there is none. The address is the vendor's noreply where one
exists, otherwise `agent@localhost` (table in `scripts/hooks/agent-signature.sh`); GitHub shows a
co-author only in the `Name <email>` form. A session may set its line once for its own worktree,
`git config --worktree agent.trailer '…'`, and `prepare-commit-msg` appends it. A hand-made commit
uses `AGENT_MANUAL_COMMIT=1 git commit …` and is marked `Agent-Env: route=manual`. `commit-msg`
refuses an unsigned or malformed signature and a missing task; `pre-push` repeats the signature check
over the pushed commits, so a `--no-verify` commit is still stopped. Merges, autosquash and reverts
written by `git revert` are exempt. Control cases: `scripts/hooks/test-agent-signature.sh`.
Set `git config core.hooksPath scripts/hooks` once per clone for these checks plus staged lint and
architecture checks on commit, build and tests on push. Match CI tools (clang-format-18, cppcheck, archcheck
v0.1.8). Check duplication with `archcheck --duplication src`. CI runs on manual dispatch.
