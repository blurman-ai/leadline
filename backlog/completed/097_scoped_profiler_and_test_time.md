# 097 — Scoped profiler (RAII guard) + cut test time from 102s to ≤5s

- Stage: cross-cutting (infrastructure), motivated by stages 3–4 (interpolate/geomorph) and tests
- Module: new `src/profile` (or `tools/`), + spot instrumentation of hot modules, + `tests`
- Complexity: medium
- Status: completed (2026-06-24)
- Opened: 2026-06-24
- Related: 076/078 (already done — fast CDT in measurements); DECISIONS.md (output determinism), test_harness.h

## RESULT (closed)

**Profiler — done.** `src/profile/profiler.h` (custom, header-only, RAII + exclusive self-time + %), behind
`LEADLINE_PROFILE`/`LL_PROFILE` flag, else no-op; harness times each test; self-test `tests/profile_test.cpp`.
Commits `1e9e4af`, `d88f4d1`.

**Test time:** **47.3s → 13.4s (Debug, ×3.5)** via safe cuts without losing invariants (headline build@101 +
sampling-stride, `ValidationInput.sampleStride`, shared mesh fixture, diag. surface_methods 101→81).
**Release: 2.11s** — goal ≤5s already met.

**Where floor is (not myth — caught by crashes/failures):** thalweg axis needs 201; synth-chart throws
*crossing constraints* below ~101/spacing-10 (generalized contours self-intersect). So further Debug cuts poorly:
heads already at validity threshold, gain ~300ms/piece vs crash-floor.

**Main Debug multiplier — `-O0`** (exact `__int128` predicates unoptimized): −O2 gives ~6×.
**Recommendation:** for quick runs — `ctest` in Release (2.1s); ≤1s in Debug unrealistic for 240 real
pipeline-tests without major restructuring (not done).

Below — original spec and chronology (how it was done / what was found / floors), as body for article.

## Why

Tests run ~**102s** (single binary `leadline_tests`, see CMakeLists `add_executable(leadline_tests …)`).
This breaks the rhythm "build → run → check gate". Goal — understand **where** time goes and cut run to
**≤5s (target ~1s)**. To measure concretely not guess, need light mechanism: guard that in **constructor**
marks function/piece start, in **destructor** marks end, and single registry sums time and call counts and
prints summary "how many percent of total time does each piece eat".

## What was found in literature (ready mechanisms)

Looked for exactly "RAII scoped profiler, aggregates time per function + % of total, portable, ideally
single-header". Candidates:

- **ctrack** (MIT, single-header `ctrack.hpp`, C++17) — nearly perfect fit. Macro `CTRACK` at scope start
  — RAII object, event written on scope exit; `CTRACK_NAME("…")` for named chunks. Aggregates call count,
  min/mean/median/max, **time active** (total) and **time active exclusive** (minus children). Output:
  `ctrack::result_print()` / `result_as_string()` / `result_get_tables()` — summary table sorted by
  exclusive-time and shows **% of total**. No dependencies (TBB optional). → <https://github.com/Compaile/ctrack>
- **easy_profiler** (yse) — RAII scoped blocks, but not single-header and heavier. → <https://github.com/yse/easy_profiler>
- **cpp-profiler** (uranix) — single-header, but lies on complex recursion. → <https://github.com/uranix/cpp-profiler>
- **nanoprof** (Kiith) — C11 single-header tracing (event timeline, not % aggregator). → <https://codeberg.org/Kiith/nanoprof>
- 2026 tools review: hacking C++ "Profiling and Benchmarking Tools". → <https://hackingcpp.com/cpp/tools/profilers>

**Literature/sources:** record listed links in `DECISIONS.md`/`THIRD_PARTY.md` when choosing variant.

## Solution — what to take (discuss and fix in DECISIONS.md)

Two options, choose one:

1. **Vendor ctrack** as `third_party/ctrack.hpp` (MIT — compatible with permissive target, see constraint §4).
   Plus: ready, tested, exact summary with %. Minus: external code, own threading/timing model.
2. **Custom minimal `src/profile`** (~50–80 lines) in project style (Allman, `name_`, single responsibility),
   inspired by ctrack but without bloat: `ScopedTimer` (ctor writes `now()`, dtor adds `dur`+1 call to
   global registry by `file:line:label` key), `report()` prints table `label | calls | total | % of total`,
   sorted by descending. Plus: min dependencies (CLAUDE.md canon "minimum, permissive only"), full control.
   Minus: write and verify ourselves.

Recommendation: **option 2** for permanent instrumentation (small, our style, easy to keep deterministic),
ctrack as reference/proto for one-off hunts if ours isn't enough. But up for discussion.

### Hard determinism requirement (DECISIONS.md)

Profiling measures wall-clock → **nondeterministic by definition**. Therefore:

- Instrumentation **must not affect pipeline output** (TIN/metrics/contours). Only measurement + print to
  stderr/report.
- Behind compilation flag (e.g., `LL_PROFILE`); in normal build `ScopedTimer` is stub (no-op, zero-cost).
- No timers inside code whose result goes into TIN or headline-number.

## What to do

1. Choose variant (vendor ctrack / custom `src/profile`), fix in `DECISIONS.md` + `THIRD_PARTY.md` with
   links above.
2. Implement mechanism: RAII guard + single registry (aggregates total time and call counts) + `report()`
   with summary "% of total time".
3. Behind `LL_PROFILE` flag; default off and zero-cost.
4. **Instrument the 102s hunt:** wrap test run / key stages and get table "who eats time". Candidates a priori
   — CDT/insertion (076/078), upscale, densify, real ingest, re-triangulation in each test.
5. By results — **cut test time to ≤5s (target ~1s)**: move expensive shared setup into shared fixture, reduce
   synthetic input sizes where size doesn't carry invariant, remove duplicate heavy runs, use Release for
   measurement run if needed (but default build stays Debug).
   **Don't** weaken invariants themselves for speed — cut cost not coverage.

## Gate (by canon: visible + verifiable)

- Visible: run with `LL_PROFILE` prints table `label | calls | total | %` summing to 100%, from which
  **immediately reads** which 2–3 pieces ate 102s.
- Visible: after optimization `ctest`/run `leadline_tests` goes **≤5s** (record before/after in `TIMELOG.md`).
- Verified: test on registry itself — two scopes with known call counts give correct call counts and
  nonzero sums; in normal build (no `LL_PROFILE`) guard is no-op.
- Verified: count of tests and set of invariants **not reduced** (cut cost not coverage).

## Progress (2026-06-24)

**Profiler done (custom).** `src/profile/profiler.h` — header-only, RAII `ScopedTimer` (ctor writes start,
dtor sums to single registry self/inclusive time + call counts), `report()` prints table `self_ms | % |
calls | incl_ms | label`, sorted by self, % sums to 100% (exclusive: child time subtracted from parent via
thread_local stack). Behind `LEADLINE_PROFILE`/`LL_PROFILE` flag; without it macros `LL_PROFILE_SCOPE/FUNC/
REPORT` are no-op (verified: normal Debug builds and passes). Harness (`tests/test_harness.h`) wraps each
test in `LL_PROFILE_SCOPE(tc.name)` and calls `LL_PROFILE_REPORT()`. Self-test: `tests/profile_test.cpp`
(call counts; exclusive ≤ inclusive; parent incl ≥ child incl). Reference — ctrack (MIT), links above.

**Diagnosis of 102s (47.3s baseline on this machine).** Profile showed: 2 tests = **86%**:
`headline_is_deterministic` (56%) + `headline_geomorph_beats_naive_in_channel_and_bank` (30%). Both call
`headlineRmse()` (3 total runs: 1 + 2 for determinism) which built truth-grid **401×401** and ran full
Stage-4 on it. None of these tests **assert value/win** — only `isfinite` and determinism (diagnostics
before 095/096). Authoritative headline-number lives in `tools/headline_gate.cpp` — grid in test was pure
duplicate cost.

**Cut made:** grid in test `headlineRmse()` → **101×101** (same 1000×1000 area, all 4 regions, same codepaths).
Invariants untouched. Result: **47.3s → 16.0s** (Debug, 234 tests green).

**Remainder to ≤5s (next pass).** After cut profile is flat, no dominant test; time spread across ~15
pipeline-tests (`probe_upscale_scene_adds_geomorph`, `surface_methods_full_comparison`,
`error_metrics_harness_valid_and_deterministic`, `sliver_refine_fan_iter_*`, `bank_membership_*`, `aniso_*`,
`surface_diag_*` …), each builds its own `buildStage4Mesh` (~80ms on 101×101). This is the floor: further
grid cuts hit **load-bearing resolution**.

**Confirmed by experiment:** attempt `thalweg seabedMesh` 201→101 broke `thalweg_pruned_channel_on_axis`
(`minOffset < 5.0` — pruned thalweg drifts from axis on coarse grid). Rolled back. Conclusion: blind grid cuts
break geometric invariants — each cut must be checked by run (worst-case not average), and part of tests 201/101
resolution carries by design.

**Two honest paths to ≤1s (need author decision):**
1. **Optimize pipeline itself** — `buildStage4Mesh` called by dozens of tests ~80ms each; bottleneck —
   insertion/location in CDT (tasks **076 fast point location**, **078 incremental local insertion**, both
   still `new`). Core speedup cheapens ALL tests at once, touching no grid or invariant. This is the right
   lever for ~1s.
2. **Shared lazy mesh-fixture** — build analytic mesh once and reuse in tests that only read it (determinism
   tests build twice by definition — don't touch them). This is new entity in harness → needs explicit consent
   (CLAUDE.md: "0 new abstractions without request").

Spot grid cuts (like headline) give a bit more, but each needs review of result and check that invariant
doesn't depend on resolution.

**Path 2 done (shared mesh-fixture).** `tests/seabed_fixture.h` — `sharedAnalyticScene(spec)` lazily builds
truth+Stage4Mesh once per GridSpec, returns const& (type system forbids mutation → only read-only tests share;
determinism-tests build their own). Migrated ~18 const-sites (thalweg 201×7, clough×4, coons×2, nielson,
powell×2, bank_pit×3, viewer_json×2, probe×4). Effect visible locally (`clough_*_interpolates` 30ms→0.9ms),
but **wall-clock didn't shift (16.0s)** — redundant builds weren't bottleneck.

**Grid cut — done (author choice "≤5s first").** Safe cuts on resolution-independent tests: headline —
build stays 101 (below ~101 synth-chart gives crossing constraints — validity threshold!), but sampling
thinned by stride 2 (`headline_is_deterministic` 1980→519ms, `headline_geomorph` 989→260ms);
`error_metrics_harness` — added `ValidationInput.sampleStride` (src, default 1 = main/ddt_truth byte-identical),
test sets 2. **Result: 47.3s → 13.4s (×3.5)**, all 240 green, no invariant touched.

**Floors (load-bearing resolution, verified by crashes/failures):** thalweg axis needs 201; synth-chart
breaks (crossing constraints) below ~101. Further cuts on heads (surface_methods, sliver_refine, probe_upscale,
bank_membership) risk quality/feature invariants — don't touch without reason.

**Root clarification (important for 076/078).** On test fixtures mesh is small (127…~1k nodes; 24k chart in
gitignored `data/`), and `locateFace` already walks DCEL from hint (sample.cpp:59) — it's fast. So weight of
heavy HEADS — dense sampling loops + iterative sliver-refine + 2× determinism-test passes.

**BUT (measured by instrumenting `delaunayConstrained` via LL_PROFILE_FUNC):** CDT-build = **2.9s = 22% of
total run**, spread over **294 calls** (~10ms each). So my early estimate "076 gives tests a bit" — WRONG:
076 speeds up long tail of ~240 pipeline-tests and removes ~these 2.9s. **Conclusion (refined): to ≤5s leads
pair — 076 (fast build, −~2.9s ceiling) + careful head cuts.** ≤1s for 240 real pipeline-tests unrealistic
without major restructuring.

## Do NOT do

- Don't pull heavy profilers (easy_profiler) or introduce TBB dependency.
- Don't let timers affect deterministic pipeline output.
- Don't speed tests by weakening/removing invariant checks (bracket/consistency/predicate-exactness).
- Don't build "profiling engine" for future (YAGNI) — one concrete mechanism.
