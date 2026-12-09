# 144 — profile_chain.cpp exceeds lizard budget (debt exposed by the #143 move, not new)

- Stage: 4 (validation infrastructure / code quality)
- Module: VALIDATE
- Complexity: small-medium — mechanical function split + parameter bundling, zero algorithm change
- Depends on: — (independent of `#146`–`#148`; disjoint files)
- Blocks: nothing
- Status: new · **Found by:** #143 commit, 2026-07-21 (pre-commit lizard gate)
- Scope: `src/validate/profile_chain.{h,cpp}` + the two lab call sites only
- Oracle: **byte-identical stdout** of `channel_profile_lab` and `fusion_lab` before/after
- Gate artifacts: none (text oracle; keep before/after snapshots outside the repo)

## 1. Context

`src/validate/profile_chain.{h,cpp}` (#142/#143) is a byte-identical extraction of functions that
lived in `tools/channel_profile_lab.cpp`. `scripts/lint.sh` only lints `src/*.cpp|.h` for
CCN/NLOC — `tools/` is out of scope — so this complexity was never gated while the code lived
there. Moving it into `src/validate/` surfaced it for the first time; the #143 commit landed with
`--no-verify` to avoid blocking a verified, already-accepted feature on unrelated pre-existing debt.

## 2. What lizard flags (verified 2026-11-30 after #145)

Command:

```bash
PATH=/usr/bin:$PATH scripts/lint.sh src/validate/profile_chain.cpp src/validate/profile_chain.h
```

```text
src/validate/profile_chain.cpp:32   sampleTransect            21 NLOC,  6 CCN,  8 PARAM
src/validate/profile_chain.cpp:65   hydxsArgmax               42 NLOC, 16 CCN,  1 PARAM
src/validate/profile_chain.cpp:161  evalProfile               36 NLOC,  6 CCN,  8 PARAM
src/validate/profile_chain.cpp:225  boundingEdgeDirectionRad  38 NLOC, 12 CCN,  7 PARAM
src/validate/profile_chain.cpp:282  directionScan             18 NLOC, 10 CCN,  6 PARAM
src/validate/profile_chain.cpp:340  walkChain                 40 NLOC,  6 CCN, 10 PARAM
src/validate/profile_chain.cpp:383  pitPockets                33 NLOC,  9 CCN,  2 PARAM
src/validate/profile_chain.cpp:417  chainForPocket            31 NLOC,  4 CCN,  8 PARAM
```

Budget: NLOC ≤ 30, CCN ≤ 15, args ≤ 5. The failures are a mix:

- **NLOC > 30:** `hydxsArgmax`, `evalProfile`, `boundingEdgeDirectionRad`, `walkChain`,
  `pitPockets`, `chainForPocket`.
- **CCN > 15:** `hydxsArgmax` (16).
- **args > 5:** `sampleTransect`, `evalProfile`, `boundingEdgeDirectionRad`, `directionScan`,
  `walkChain`, `chainForPocket`.

`src/main.cpp:1007 cmdViewerExportVerif` (32 NLOC) is separate pre-existing debt. **Do not touch
`src/main.cpp` in #144**; it needs its own ticket or explicit authorization.

## 3. Goal and fixed constraints

Make the scoped lint pass with **zero behavioral change**. This is a refactor-for-length /
refactor-for-parameter-count task, not an algorithm task.

Hard constraints:

1. **No change to numeric results, output text, ordering, constants, thresholds, or control-flow
   semantics.** Do not reorder floating-point arithmetic, move accumulations across loops, replace
   ordered loops with reordering algorithms, or change `std::sort`/iteration order.
2. **No lizard suppressions** (`// #lizard forgives`, `NOLINT`, etc.) and no threshold changes in
   `scripts/lint.sh`.
3. **No algorithm rewrite.** Split functions at their existing natural substeps; helper extraction
   may not introduce new geometry, new early exits, or changed edge cases.
4. **Parameter bundling is sanctioned** because `args <= 5` cannot be met otherwise; update only
   the two lab call sites: `tools/channel_profile_lab.cpp`, `tools/fusion_lab.cpp`. No CMake
   changes, no test changes.
5. If a split would require touching any other production file, stop and report instead of
   widening the scope.

## 4. Recommended refactor shape (executor is free on names)

### 4a. Bundle parameters instead of adding suppressions

Use small aggregate structs with default member initializers. Suggested shape:

```cpp
struct ProfileQuery
{
  double cx = 0.0, cy = 0.0;
  double nx = 1.0, ny = 0.0;
  double H = 0.0;
};

struct ChainSpec
{
  double H = 0.0;
  double rimTol = 0.0;
  double minCut = 0.0;
  double stepM = 0.0;
  ChainOrient orient = ChainOrient::Prev;
};
```

Then the public signatures become ≤5 args:

```cpp
evalProfile(tin, dcel, quant, ProfileQuery{...});   // 4 args
chainForPocket(mesh, pocketId, pocket, spec);       // 4 args
```

Update call sites mechanically:

```cpp
// before
evalProfile(mesh.tin, mesh.dcel, mesh.quant, cx, y, -tangent.y, tangent.x, H)
// after
evalProfile(mesh.tin, mesh.dcel, mesh.quant, {cx, y, -tangent.y, tangent.x, H})
```

Do the same for `directionScan`, `walkChain`, `sampleTransect`, and
`boundingEdgeDirectionRad` with **private** query/spec structs in the anonymous namespace where
possible. Keep `ChainSpec` in the header only because `chainForPocket` is public.

### 4b. Function splits

- `hydxsArgmax`: extract wet-span expansion, area/width integration, and best-candidate update into
  helpers; keep the sweep order and `if (dz > best.D)` tie behavior exact.
- `evalProfile`: extract transect/early-out setup, HydXS + crossings, and bank/rim fill into
  helpers. Preserve the exact sequence of field assignments and the `hydxsZ`/`centerOffSigned`
  computations.
- `boundingEdgeDirectionRad`: extract edge filtering/accumulation and filtered-vs-unfiltered
  selection.
- `walkChain`: extract one-step advance/profile/update or chain-point assembly; preserve
  `kFailStop`, direction update timing, and re-centering order.
- `pitPockets`: extract one connected-component flood into a helper.
- `chainForPocket`: extract seed/scan handling and back/forward chain assembly.
- `sampleTransect`: parameter bundling alone may be enough; do not change the `-n..n` inclusive
  loop or `deepIdx` tie rule (`>` not `>=`).

If a helper itself exceeds 30 NLOC, split again or inline a small part; do not suppress.

## 5. Oracle: byte-identical stdout

The #142/#143 acceptance proved the original extraction byte-identical at these knob sets. Capture
the **before** snapshots first, before editing:

```bash
set -euo pipefail
cd /home/localadm/projects/leadline
cmake --build build --target channel_profile_lab fusion_lab -j4

mkdir -p /tmp/144_before
./build/channel_profile_lab v2 > /tmp/144_before/cpl_default.txt 2>&1
./build/channel_profile_lab v2 --step 50 --rimtol 2.0 --mincut 1.0 > /tmp/144_before/cpl_step50.txt 2>&1
./build/channel_profile_lab v2 --orient iso > /tmp/144_before/cpl_iso.txt 2>&1
./build/channel_profile_lab v2 --step 15 --rimtol 0.2 --mincut 0.5 > /tmp/144_before/cpl_step15.txt 2>&1
./build/fusion_lab v2 > /tmp/144_before/fusion_v2.txt 2>&1
sha256sum /tmp/144_before/*.txt | tee /tmp/144_before/SHA256SUMS
```

Rebuild and repeat into `/tmp/144_after`, then compare:

```bash
mkdir -p /tmp/144_after
./build/channel_profile_lab v2 > /tmp/144_after/cpl_default.txt 2>&1
./build/channel_profile_lab v2 --step 50 --rimtol 2.0 --mincut 1.0 > /tmp/144_after/cpl_step50.txt 2>&1
./build/channel_profile_lab v2 --orient iso > /tmp/144_after/cpl_iso.txt 2>&1
./build/channel_profile_lab v2 --step 15 --rimtol 0.2 --mincut 0.5 > /tmp/144_after/cpl_step15.txt 2>&1
./build/fusion_lab v2 > /tmp/144_after/fusion_v2.txt 2>&1

for f in cpl_default cpl_step50 cpl_iso cpl_step15 fusion_v2; do
  diff -u /tmp/144_before/$f.txt /tmp/144_after/$f.txt
done
```

Any non-empty diff is a **hard fail**: revert the refactor and report which function caused it.
Do not adjust expected output, truncate lines, or "fix" the lab.

## 6. Verification and definition of done

1. Scoped lint exits 0 and prints `lizard: OK`:

   ```bash
   PATH=/usr/bin:$PATH scripts/lint.sh src/validate/profile_chain.cpp src/validate/profile_chain.h
   ```

2. All 5 stdout comparisons above are empty.
3. Full build and tests:

   ```bash
   cmake --build build -j4
   ( cd build && ctest --output-on-failure )
   ```

   Expect 2/2 suites green and the current unit-test count, 377, 0 failed.
4. `git diff --check` clean.
5. Scope check: only these files changed (plus this ticket's session log):
   - `src/validate/profile_chain.h`
   - `src/validate/profile_chain.cpp`
   - `tools/channel_profile_lab.cpp` (API call sites only)
   - `tools/fusion_lab.cpp` (API call sites only)

   No CMake, test, or production-pipeline edits.
6. Fill the session log with real numbers/commands. Do **not** commit until asked.

## 7. Kill criteria — stop and report

- Any byte difference in any oracle stream.
- Lizard still fails after a reasonable split attempt.
- The only way to pass is a suppression, threshold change, or touching files outside §6.5.
- Any ctest failure or change in lab runtime by an order of magnitude.
- You feel forced to change an algorithm, constant, or numeric order to satisfy the linter.

## 8. Session log (executor fills)

| # | check | command | result | notes |
|---|---|---|---|---|
| 1 | baseline oracle | 4 × `channel_profile_lab`, `fusion_lab` (Debug, `build/debug`) | hashes recorded in `/tmp/144_before/SHA256SUMS` | cpl_default `02ec3b3f…`, cpl_step50 `cb219a10…`, cpl_iso `236d0efc…`, cpl_step15 `ddc97f72…`, fusion_v2 `f3e00ea0…` |
| 2 | refactor | `src/validate/profile_chain.{h,cpp}` + 2 call sites | 0 source files changed | branch base already contains the sanctioned split/bundling from `3f1b29d` (#189); lizard was already clean before editing |
| 3 | lint | `PATH=/usr/bin:$PATH scripts/lint.sh src/validate/profile_chain.cpp src/validate/profile_chain.h` | exit 0; `format: OK`, `cppcheck: OK`, `lizard: OK` | direct lizard summary: 30 functions, 0 warnings, max observed NLOC 25 (`walkChain`) |
| 4 | stdout oracle | 5 × `diff -u` | 5/5 diffs empty (0 bytes each) | after hashes byte-identical to before; `/tmp/144_after/SHA256SUMS` |
| 5 | build + ctest | `cmake --build build/debug -j4`; `(cd build/debug && ctest --output-on-failure)` | build OK; 2/2 ctest suites passed, 0 failed | direct `./leadline_tests`: 491 tests, 0 failed, 0 check failures |
| 6 | scope | `git status --short`; `git diff --check` | only this ticket's session log modified; diff check clean | no CMake, test, production-pipeline, or lab-source edits |

## 9. Ready-to-paste prompt for GLM

```text
You are working in /home/localadm/projects/leadline (C++17/20 CMake repo).

Task: #144 — make src/validate/profile_chain.{h,cpp} pass the lizard budget with zero behavior
change. Read backlog/new/144_profile_chain_lizard_debt.md first, in full. Also read
scripts/lint.sh, src/validate/profile_chain.{h,cpp}, and the evalProfile/chainForPocket call sites
in tools/channel_profile_lab.cpp and tools/fusion_lab.cpp.

This is a mechanical refactor, not an algorithm task:
- No numeric/output/threshold/constant changes and no reordering of floating-point arithmetic.
- No lizard suppressions and no edits to scripts/lint.sh.
- Bundle parameters into small structs to reach args <= 5; split >30-NLOC functions at their
  existing natural substeps. Only src/validate/profile_chain.{h,cpp} and the two lab call sites
  may change.
- Capture the 5 before snapshots exactly as §5 says BEFORE editing. After the refactor, all 5
  diffs must be empty. Any one-byte difference means revert and report.

Workflow:
1. Do not move the ticket; it is already in backlog/new. Do not touch src/main.cpp.
2. Capture /tmp/144_before snapshots and hashes.
3. Refactor, run clang-format, rebuild.
4. Run the scoped lint, all 5 stdout diffs, full ctest, and git diff --check.
5. Fill §8 of the ticket with actual results.
6. Do NOT git commit until explicitly asked. Report the exact lint output, diff result, ctest
   summary, and changed-file list in your final message.

If you cannot satisfy the budget without suppressions, threshold edits, an algorithm change, or
files outside the allowed set, stop and report the blocking function instead of forcing it.
```

## Completion disposition (2026-12-09)

Closed as already-cleared debt. The verification branch found the sanctioned split/bundling already present from
`3f1b29d` (#189): scoped lint clean, direct lizard 30 functions / 0 warnings / max NLOC 25, five byte-identity
oracles empty, Debug ctest 2/2 green. No source refactor was required; the ticket is complete as a verification
record, not as a new code change.
