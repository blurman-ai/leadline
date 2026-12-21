# 241 — Product E2E smoke test, 5 s whole-chart performance budget, and RSS cap

- Stage: 4 → 5 bridge (product quality & performance)
- Module: `src/geomorph/channel_axes_chart.cpp`, `src/geomorph/channel_axes.cpp`, `tests/`, `tools/`
- Depends on: #171 (ISO2 confidence), #172 (`tension` default), #238 (C++ channel-axis detector)
- Complexity: medium (≤ 1 agent-day)
- Touches: `src/geomorph/channel_axes_chart.cpp`, `src/geomorph/channel_axes.cpp`, `tests/product_e2e_test.cpp` (new), `tools/product_perf_gate.cpp` (new), `CMakeLists.txt`

## Why

In #238 the author set a concrete product requirement: **a whole chart — dense isobaths, confidence, and channel axes included — must process in at most 5 s** (Release build), without memory spikes. Today:
1. Adding `detectChartChannelAxes` in #238 raised peak RSS on `GR4APP12` from **80 MB to 312 MB** (full-chart `AnalysisGrid` + up to 16 concurrent worker threads allocating tile scratch matrices simultaneously).
2. We have 550+ unit tests on internals, but no single end-to-end product test and timing/memory gate covering `readChart → buildSurface(kDefaultSurfaceMethod) → writeIsoV2 + writeChannelAxes + checkIsobathInvariants`.

## Scope

1. **Product E2E invariant & contract test (`tests/product_e2e_test.cpp`, wired into `ctest`).**
   - Run the full default product pipeline (`buildSurface` with `surface::kDefaultSurfaceMethod`, `writeIsoV2`, `writeChannelAxes`, `checkIsobathInvariants`) on both an analytic seabed chart and `tests/fixtures/real/enc_us5ny1cm_sub.chart`.
   - Assert:
     - original chart soundings and contour vertices reproduced with zero deviation;
     - `dangling_interior_ends == 0` and `isobath_on_land == 0`;
     - ISO2 header/provenance present and every emitted segment has finite `meanConfidence` and `minConfidence` in `(0, 1]` (`minConfidence <= meanConfidence`);
     - every emitted channel axis has finite coordinates, positive `widthM`, and valid `SectionStatus`;
     - two consecutive runs produce byte-identical `.iso` and `.iso.channels`.
2. **Phase timing & peak-RSS benchmark (`tools/product_perf_gate.cpp`).**
   - Built in default product/test build (links `leadline_product` only).
   - Accepts one or more `.chart` paths and `--max-seconds <budget>` (default `5.0`) + `--max-rss-mb <cap>` (default `200`).
   - Measures wall-clock ms per stage: `read_chart`, `base_cdt`, `tension_surface`, `slice_and_confidence`, `channel_axes`, `write_outputs`, plus Linux `/proc/self/status` `VmHWM` (peak RSS). Prints a deterministic TSV table.
3. **Reduce channel-axis peak RSS (`src/geomorph/channel_axes_chart.cpp`, `src/geomorph/channel_axes.cpp`).**
   - Bound concurrent tile scratch memory (cap worker count or reuse per-thread scratch / sample per-tile window directly from `baseTin` + `Dcel` instead of materializing an oversized full-chart grid + 16 simultaneous tile heaps), keeping `detectChartChannelAxes` output **byte-identical** on all fixtures and tune charts while bringing `GR4APP12` peak RSS down toward ≤ 160 MB.
   - If any chart in `data-local/crossband_typed_194` (when present) exceeds 5.0 s in Release (`build_rel` / `-O3`), report the exact per-phase bottleneck table and apply safe hot-spot wins that preserve byte-identical output.

## Definition of Done

- [ ] `product_e2e_test` passes in `ctest` (analytic + real ENC fixture, invariants + ISO2 + channels + determinism).
- [ ] `detectChartChannelAxes` output remains byte-identical on `channel_axes_test` and real fixtures, with peak RSS on `GR4APP12` reduced substantially from 312 MB (target ≤ 160 MB; if `data-local/` is absent, verify proportional RSS reduction on the largest committed fixture/synthetic grid).
- [ ] Release timing table recorded in the ticket closure notes showing wall-clock s and peak RSS per chart against the 5 s target.
- [ ] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) (one public type per header, ≤ 30 lines/fn, ≤ 4 params, no `std::span`); `scripts/check.sh` green.
