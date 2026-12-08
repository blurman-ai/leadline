Create git commit with auto-detected changes following Conventional Commits 1.0.

Argument (optional): type hint (e.g., `/commit fix` or `/commit docs`).

Adapted from archcheck. Gates are conditional: run only if corresponding
infrastructure already exists (it may not exist on greenfield stage).

## Steps

1. `git status` — changed/untracked files.
2. `git diff` — content of changes.
3. **Auto-format (if `.clang-format` exists)** — reformat changed/new `.h`/`.cpp`:
   ```bash
   { git diff --name-only HEAD; git ls-files --others --exclude-standard; } \
     | grep -E '\.(h|cpp)$' | xargs -r clang-format -i
   ```
4. **Build + test gate (if `CMakeLists.txt` exists)** — real Debug build and tests:
   ```bash
   cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
   cmake --build build/debug
   ( cd build/debug && ctest --output-on-failure )
   ```
   Any step fails — **stop**, output result, do not proceed until fixed.
5. **Gate image.** If commit closes/advances a stage — verify its image exists in `gates/`
   and reference it in body. No image — stage is not closed (AGENTS.md).
6. **Clean-room self-check.** If commit introduces a nontrivial method — is there an entry in
   `DECISIONS.md` with a public source? No source — **stop** and ask the user
   (AGENTS.md §1), do not commit.
7. Compose message per Conventional Commits:
   ```
   <type>(<scope>): <subject>

   [optional body]

   [optional trailers]
   ```
8. **Show message to user and WAIT for confirmation.** For edits — rewrite and show again.
9. Stage only relevant files (no keys/secrets; related `.h`+`.cpp` together;
   binaries/gate images — only if they belong to commit).
10. Create commit via heredoc.
11. **Push — only if remote exists and user is not on default-branch-without-upstream.** No
    remote — skip, tell user. Do not use force-push.
12. `git status` after — verify success.

## Type

| Type | When |
|---|---|
| `feat` | new pipeline functionality |
| `fix` | bug fix |
| `docs` | documentation only (BRIEF, DECISIONS, GLOSSARY, …) |
| `refactor` | code change without behavior change |
| `test` | tests or invariant checks |
| `build` | build system (CMake, dependencies) |
| `ci` | CI configs |
| `perf` | optimization |
| `chore` | routine: repo infrastructure, skills, configs, renames |

## Scope

| Scope | Subsystem |
|---|---|
| `ingest` | DTM/chart loading, sparse source |
| `predicates` | exact integer orient2d/incircle |
| `cdt` | triangulation |
| `walls` | break-edges / walls |
| `dcel` | half-edge topology |
| `interpolate` | face interpolation |
| `contour` | contouring / marching |
| `geomorph` | slope/flow/curvature/thalwegs over TIN |
| `routing` | routing demo, passability, confidence |
| `validate` | ground truth comparison, invariants |
| `tools` | render/plotting (Python, graphics only) |
| `gates` | visual gate images |
| `build` | CMake, packaging |
| `docs` | BRIEF / GLOSSARY / DECISIONS / TIMELOG / THIRD_PARTY |
| `claude` | `.claude/` (settings, skills) |
| `tasks` | `backlog/` |

Multiple scopes — choose the most representative or omit.

## Subject

≤ 72 characters, lowercase, no period, imperative (`add`, not `added`). Can include `(#NNN)`.

## Body

After blank line. What and why, not how. When closing a stage — reference to gate image.
For tests — block:
```
Tests-Run: test1, test2
Tests-Result: X/Y PASSED
```

## Trailers (AI audit)

```
AI-Assisted: Claude
Verified: <autotest / manual / build / gate-eyeballed / nothing>
Risk: low|med|high (reason)
Co-Authored-By: Claude <noreply@anthropic.com>
```

| Trailer | When mandatory |
|---|---|
| `AI-Assisted:` | any AI involvement |
| `Verified:` | always when `AI-Assisted` |
| `Risk:` | predicate changes, CDT, DCEL, geomorphology; code deletion |
| `Co-Authored-By:` | AI wrote significant portion |

**Risk:** `low` — docs/comments/minor; `med` — new code, refactoring without semantic change;
`high` — predicates, geometric core (cdt/dcel), geomorphology, data format, invariants.

## Separate commits

- Code separate from tests/fixtures.
- Geometric core separate from infrastructure.
- Refactoring separate from features.
- Documentation-only — separate commit.

## IMPORTANT

- Heredoc to preserve formatting.
- Match existing code style.
- Only actually changed files.
- Unclear what to include — ask.
- **Never commit without explicit command** (`/commit` or "make a commit").
