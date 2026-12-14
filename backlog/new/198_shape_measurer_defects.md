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
