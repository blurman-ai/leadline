# 241 — Product E2E smoke test, 5 s whole-chart performance budget, and RSS cap

> **Progress 2026-12-21: product E2E `ctest` added; `tools/product_perf_gate.cpp` measures the phase table and VmHWM; channel-axis peak RSS on GR4APP12 fell 312 → 157 MB (≤ 160 target) by capping tile workers at 3 and running the detector before the tension solve. The 5 s whole-chart budget is NOT met (see the table below).**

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

- [x] `product_e2e_test` passes in `ctest` (analytic + real ENC fixture, invariants + ISO2 + channels + determinism).
- [x] `detectChartChannelAxes` output remains byte-identical on `channel_axes_test` and real fixtures, with peak RSS on `GR4APP12` reduced substantially from 312 MB (target ≤ 160 MB; if `data-local/` is absent, verify proportional RSS reduction on the largest committed fixture/synthetic grid).
- [x] Release timing table recorded in the ticket closure notes showing wall-clock s and peak RSS per chart against the 5 s target.
- [x] Follow [docs/ENGINEERING.md](../../docs/ENGINEERING.md) (one public type per header, ≤ 30 lines/fn, ≤ 4 params, no `std::span`); `scripts/check.sh` green.

## Measurements 2026-12-21 (Release, `build_rel`)

`build_rel/product_perf_gate <chart...> --max-seconds 5 --max-rss-mb 160`, one TSV row per chart:
`read_chart, base_cdt, channel_axes, tension_surface, slice_conf, write` in ms, then VmHWM.
**VmHWM is process-wide and monotonic**, so the RSS column is exact only for the first chart of a
process; later charts inherit the earlier peak as an upper bound. GR4APP12's 157 MB is from its own
standalone run.

| Chart | total s | axes s | tension s | slice+conf s |
|---|---|---|---|---|
| NO3B1208 | 323.8 | 15.6 | 145.3 | 129.6 |
| AU439145_legacy | 168.2 | 17.4 | 81.3 | 53.3 |
| AU439145 | 162.1 | 20.5 | 72.8 | 57.6 |
| US3EC08M | 70.0 | 11.7 | 35.8 | 17.7 |
| GR3CFQQK | 64.9 | 12.9 | 18.6 | 29.2 |
| GR4APP12 | 43.3 | 10.0 | 9.2 | 21.4 |
| NO5E1209 | 38.4 | 1.5 | 20.8 | 12.8 |
| JP54NC8J | 31.5 | 3.9 | 8.3 | 18.1 |
| JP34NC8G | 27.5 | 6.8 | 8.5 | 9.9 |
| GR5QQK08 | 23.5 | 1.3 | 6.4 | 12.5 |
| JP54NC8H | 21.4 | 2.6 | 5.1 | 11.4 |
| JP44MONC | 13.7 | 8.3 | 3.1 | 2.1 |
| GR5QQK01 | 12.1 | 1.6 | 4.2 | 5.6 |
| GR5V6K03 | 10.1 | 1.1 | 2.1 | 5.9 |
| NO5D1311 | 8.9 | 5.2 | 1.7 | 1.7 |
| AU5HIN01 | 3.5 | 0.8 | 1.5 | 1.0 |
| NO5D1211 | 2.7 | 0.6 | 0.6 | 1.1 |
| US5BALAF | 2.4 | 1.3 | 0.7 | 0.2 |
| AU5HAS01 | 2.2 | 0.4 | 0.7 | 1.0 |
| US5BALAD | 1.7 | 0.5 | 1.0 | 0.2 |
| JP54MONC | 1.1 | 0.5 | 0.5 | 0.2 |
| GR5V6K02 | 1.0 | 0.2 | 0.3 | 0.4 |
| JP54MOND | 0.9 | 0.4 | 0.4 | 0.1 |
| US5BALAE | 0.75 | 0.3 | 0.3 | 0.1 |
| AU5CPT01 | 0.35 | 0.1 | 0.1 | 0.1 |

**15 of 25 charts exceed 5 s** and 4 exceed 60 s. The 5 s whole-chart budget is NOT met.

**Bottleneck.** `attachIsoConfidence` is the largest single phase on GR4APP12 (16.5 s of the 35 s
measured in isolation; slicing itself is 0.7 s), because every isobath segment is sampled five times
through `ConfidenceField::atGrid` (nearest-segment searches plus the original-chart P1 location). The
tension solve is second (7–10 s on GR4APP12, 145 s on NO3B1208). No time hot-spot was changed: the
host does not permit `perf`, and rewriting the confidence sampler risks the byte-identical contract.
The safe win applied is structural: the detector runs before the tension solve (memory), with no
change to any emitted byte.
