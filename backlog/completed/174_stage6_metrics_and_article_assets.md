# 174 — Stage 6a: `leadline report` reproducible validation and benchmark CLI

> **Closed 2026-12-21: `leadline report` shipped: naive vs promoted `tension` per chart, hard invariants, iso_eye quality delta (sharp turns > 50° and turns °/km added to `IsoStats`), product confidence mean/p10/low share, channel axes, node counts, and an optional held-out truth guard. `metrics.csv`/`metrics.md` are byte-identical across runs; `--timings` writes wall times to a separate `timings.csv`. `tests/report_cli_test.cpp` covers an analytic truth-backed chart and the real ENC fixture.**

- Stage: 6
- Module: `src/validate/`, `src/cli/`
- Depends on: #171 (confidence), #172 (`tension` default)
- Blocks: #244 (Stage 6b article package)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/cli/report.{h,cpp}` (new), `src/cli/product_registry.cpp`, `CMakeLists.txt`, `tests/report_cli_test.cpp` (new)

## Goal

Provide one reproducible product CLI command (`leadline report`) that runs `naive` vs the promoted product default (`tension`) on one or more charts (or a manifest) and writes deterministic Markdown + CSV tables of hard invariants, isobath smoothness/break improvement, confidence coverage, runtime, and held-out depth error where a truth grid is supplied.

*(Absorbs legacy June validation spec #038, updated to the current `buildSurface` registry and `src/validate/` metrics.)*

## Scope

1. **Product CLI command (`src/cli/report.{h,cpp}`, registered in `src/cli/product_registry.cpp`).**
   Usage:
   ```
   leadline report <outdir> <chart> [<chart>...] [--truth <chart.grid>] [interval] [maxDepth]
   ```
   - For each input `.chart`:
     - Builds `SurfaceMethod::Naive` and `surface::kDefaultSurfaceMethod` (`Tension`) via `buildSurface`.
     - Computes in C++ using existing `leadline_product` validators (`checkIsobathInvariants`, `iso_eye`, `error_metrics`, `ConfidenceField`):
       - **Hard invariants:** `originals_moved` (max |Δx|, |Δy|, |Δz| on `[0, originalNodeCount)` — must be 0), `dangling_interior_ends`, `isobath_on_land`;
       - **Isobath quality delta (`naive` → `product`):** emitted segment count, total length (m), sharp turns `> 50°` count, turns deg/km (`iso_eye`);
       - **Confidence & channels:** mean/p10 segment confidence, low-confidence (`< 0.55`) share, detected `#238` channel-axis count and total supported length (m);
       - **Held-out truth guard (when `--truth <grid>` is given for a synthetic/DTM-backed chart):** overall depth RMSE, MAE, max abs error for `naive` vs `product`, and `% RMSE reduction`;
       - **Performance:** deterministic node count (`orig -> final`); optional `--timings` flag writes a separate non-deterministic `timings.csv` so `metrics.csv` / `metrics.md` stay 100% byte-identical across runs.
2. **Deterministic artifacts in `<outdir>`.**
   - `metrics.csv` — fixed column order and fixed `%.4f` formatting;
   - `metrics.md` — clean GitHub-Markdown report table beginning with the advisory framing disclaimer (`BRIEF.md §0.5`).
3. **Tests (`tests/report_cli_test.cpp`).**
   - Runs `leadline report` on analytic seabed (`--truth` grid) + `tests/fixtures/real/enc_us5ny1cm_sub.chart`;
   - Asserts all hard invariant violation columns equal `0`, `metrics.csv` and `metrics.md` exist with disclaimer and non-NaN numbers, and two runs produce byte-identical `metrics.csv` and `metrics.md`.

## Definition of Done

- [ ] `leadline report` compiled in `leadline` (links `leadline_product` only) and registered in `product_registry.cpp`.
- [ ] `tests/report_cli_test.cpp` passes in `ctest` (hard invariants 0, truth RMSE comparison, byte-identical determinism).
- [ ] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) and [AGENTS.md](../../AGENTS.md); `scripts/check.sh` green.
