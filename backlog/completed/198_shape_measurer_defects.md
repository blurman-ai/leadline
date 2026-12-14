# 198 — Shape measurers disagree with themselves: segment order, empty PASS, a sample that moves with the candidate

- Stage: 4 instruments
- Module: VALIDATE / tools
- Size: at most one agent-day
- Depends on: —
- Blocks: #199, #201, every shape claim
- Touches: src/validate/strip_bench.*, the shape measurer (existing eye or tools/), tests/
- Filed: 2026-12-14, split from #195 (DECISIONS 2026-12-14)

## Goal
A shape measurer whose numbers can be used to compare surfaces (RESEARCH_LOOP, measurer rule): the same
line scores the same whatever its segment order, an empty sample is FAIL, and every compared candidate is
scored on one frozen sample. It lives in tested project code, not in `scratch/`.

## Evidence
From `scratch/inverse/audit_1214/AUDIT.md` (archive branch `codex/195-inverse`, commit `c927e09`; `git show c927e09:scratch/inverse/audit_1214/AUDIT.md`):
1. **Order.** NO5D1211, hidden 20 m, identical undirected segments, 100 permutations: the control passed 13
   times and failed 87; the reported max turn moves between 67.53° and 82.95°. Stitching seeds the chain and
   resampling starts at one end (`scratch/inverse/iso_quality.cpp`).
2. **Empty PASS.** A bbox-filtered empty result passes; the bbox depends on REF and cannot classify water.
3. **Moving sample.** Since `56a7f9e` `strip_bench` derives the automatic reach from the reconstructed
   samples, so the scored sample changes with the candidate. On JP44MONC 10 m, 1 688 of 10 586 reference
   rows drop out under kink-split, and the p95 direction flips with whose reach is used
   (467.61 → 402.55 m vs 370.67 → 406.04 m).
4. **Zeros.** Full plots in `ps_c1_probe` write initialised zeros instead of distances; numbers from them
   are void.

## Scope
- One measurer: extend the existing eye that covers this (`iso_eye`, `kink_audit`, `crossband_bench`) or
  bring `iso_quality` into `tools/`; do not keep two.
- Order-invariant stitching and resampling.
- Excluded and empty parts are reported with their lengths; an empty sample is FAIL with its reason.
- The sample and reach are derived from the reference only (or read from a frozen file), identical for
  every candidate; the measurer prints the sample's row count and hash.

## Промер
- 100 permutations of NO5D1211 h20 give one max-turn value.
- An empty sample gives FAIL.
- Two candidates on JP44MONC 10 m print the same sample hash and row count.
- AUDIT §2 table re-quoted under the fixed measurer.

## Done when
Each of the four defects has a test shown red on the old code and green after; Debug ctest green.
Stop at one agent-day: record what is done and file the rest.

## Result (2026-12-14)
- **Fixed:**
  1. Order-invariant canonical stitching + symmetric resampling in `src/validate/iso_quality.{h,cpp}` + `tools/iso_quality.cpp`.
     100 permutations + random endpoint flips of `NO5D1211_h20_2500.plot` produce 1 identical RECON row (`maxTurn10=152.64`, `maxTurn3=159.44`, `spikes50=20`, `sampleHash=c898942cc1c8552a`).
  2. Empty sample (raw, missing `RECON`, or emptied by bbox filter) returns `FAIL` with explicit reason (`empty_recon`, `empty_ref`, `empty_after_filter`) and reports excluded segment count and length (`exclM`).
  3. `src/validate/strip_bench.cpp` now derives automatic `bracketReachM` from `pts.ref` alone and computes `refSampleCount` + `refSampleHash` (FNV-1a); `crossband_bench` prints `ref_sample_n` and `ref_sample_hash`. On `JP44MONC.chart` holdout 10 m (step 25 m), `naive` and `canonical` print identical `reach_m=13991.2 ref_sample_n=5930 ref_sample_hash=728a922beb8e30dd`.
  4. Void zero `META` distances on non-coincident lines fail as `FAIL(zero_meta_distance)`; `writeHoldoutPlot` writes `nan` and `recon_n=0` instead of zeros when empty.
- **AUDIT §2 re-quoted under fixed reference-derived reach (`clean.plot` vs `split.plot` on `JP44MONC.chart`, 10 m):**
  - step 25 m (`refReach=13991.17 m`, `refSampleN=5930`, `hash=728a922beb8e30dd`): `recon p95` `499.506 → 429.127`, `ref p95` `381.499 → 407.115`, `ref max` `807.780 → 1181.261`.
  - step 10 m (`refReach=14279.77 m`, `refSampleN=10793`, `hash=6440825956a9ea64`): `recon p95` `504.878 → 451.738`, `ref p95` `382.681 → 408.493`, `ref max` `807.780 → 1180.904`.
- **Tests:** Debug `ctest` 3/3 PASSED (`leadline_tests`, `s57_slcons_filter`, `gallery_profile_parity`); `scripts/lint.sh` green.
