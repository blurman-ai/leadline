# 247 — Whole-chart 5 s Release performance budget

- Stage: product performance (Stage 4 → 5 bridge)
- Module: `src/geomorph/confidence.cpp` (hot spot), `src/interpolate/tension_surface.cpp`, `src/geomorph/channel_axes.cpp`
- Depends on: #241 (perf gate and the measured table), #238 (author's 5 s requirement)
- Complexity: hard (split below)
- Touches: `src/geomorph/confidence.{h,cpp}`, `src/interpolate/tension_surface.cpp`, `src/geomorph/channel_axes.cpp`, `tests/product_e2e_test.cpp`, `tools/product_perf_gate.cpp`

## Why

The author's product requirement (#238, 2026-12-21): **a whole chart — dense isobaths, confidence and
channel axes included — is processed in at most 5 s in Release.** #241 measured the default product
path on all 25 charts of `data-local/crossband_typed_194`: 15 exceed 5 s and 4 exceed 60 s
(`NO3B1208` 324 s, `AU439145_legacy` 168 s, `AU439145` 162 s, `GR3CFQQK` 65 s); `GR4APP12` is 43 s.
Peak RSS is already inside its target (157 MB on `GR4APP12`), so the remaining gap is purely time.
The full per-chart table is in `backlog/completed/241_product_e2e_perf_and_memory_gate.md`.

## Where the time goes (`GR4APP12`, Release, #241)

| Phase | s | Note |
|---|---|---|
| `attachIsoConfidence` | ~16.5 | 5 samples per segment through `ConfidenceField::atGrid`: nearest-segment searches plus original-chart P1 location. Slicing itself is 0.7 s. |
| channel axes | ~10 | 3 tile workers (the RSS cap from #241). |
| tension solve | ~9 | The product default solve. |
| read/base CDT/write | ~2 | |

## Work, split into verifiable results

1. **Measure first.** Use `product_perf_gate` phases plus targeted micro-timers (the host does not
   permit `perf`). Record before/after per chart in this ticket.
2. **Cut the confidence sampler.** Hoist the per-segment work that is recomputed for each of the five
   samples (face depths, level bracket, face-local morphology inputs) and avoid repeated
   nearest-segment searches where the exact result can be reused.
   **Guard:** `.iso` and `.iso.channels` on `enc_us5ny1cm_sub` and `GR4APP12` stay byte-identical to
   the pre-change run (`product_e2e_test` already pins determinism; compare against a saved run).
3. **Then the tension solve and the channel detector**, in that order, only if still over budget.
4. **Re-measure all 25 charts** with `product_perf_gate --max-seconds 5` and record the table here.

## Definition of Done

- [ ] Every chart in `data-local/crossband_typed_194` runs in ≤ 5 s Release, or the remaining floor per chart is measured and recorded with its reason.
- [ ] `.iso` and `.iso.channels` are byte-identical to the pre-change run on `enc_us5ny1cm_sub` and `GR4APP12` (no output change from any speed-up).
- [ ] `ctest` green; `scripts/lint.sh` clean for the touched files.
