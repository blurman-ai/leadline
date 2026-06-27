# 080 — Sliver residue stopping criterion: harm of pinned vs accept real-steep

- Stage: 4
- Module: GEOMORPH / VALIDATE
- Complexity: medium
- Depends on: 077 (apex fix), 058 (harm classifier)
- Blocks: closure of 077

## Context (what is already measured — JOURNEY §48)
After apex mastery (077, commit 5d3ec8f) spanning residue on final mesh splits into THREE populations
(tool `tools/sliver_residue.cpp`, run across 4 charts):
- **PINNED (2/3–4/5)** — sharp tip (apex = min-angle vertex) on constrained edge; we do NOT touch them
  by design (author's rule "skip contour-pinned", else bloat cascade §45).
- **FREE-shallow** — on shallow charts mostly drop <2m (weak artifact).
- **FREE-steep** — on steep charts mostly drop >5m = real steep slope (accept, don't "fix").

No single "interior+steep" bug-class exists → we are at a defensible stopping point. Remains to close one
honest question before declaring 077 complete.

## What to do
**Single responsibility: prove by MEASUREMENT whether PINNED residue harms the product, and set stopping criterion.**
- Main question: **does apex-pinned sliver distort synthetic isobaths of Stage 3?** Cannot transfer benign
  numbers from `sliver_classify` (there population "long edge on contour" ≠ "apex on contour" — that would be
  unjustified leap, JOURNEY §47.2/§48). Need direct measurement ON THE RESIDUE:
  - On FINAL (after refineSliverClustersIter) mesh run isobath generator (`contourLevels` over TIN, contract
    `src/contour_tin.cpp`) at chart levels;
  - count how many isobath segments fall INSIDE PINNED-slivers vs FREE-slivers (by span-buckets) vs
    non-slivers. If PINNED has ≈0 segments → benign confirmed by measurement (isobath doesn't cross them).
  - Extend `tools/sliver_residue.cpp` OR separate `tools/sliver_harm.cpp` (tool, ungated).
- Set **stopping criterion for 077**: under what numbers residue is acceptable (e.g., 0 isobaths
  in PINNED AND FREE-steep marked confidence, not "fixed"). This in DECISIONS, not code.
- FREE-shallow (<0.5m, hundreds on NY/CA13): assess if cheap targeted pass is worth it — but do NOT start
  insertion until harm is proven (rule §47.3: don't fix mechanism until discriminating number shows problem).

## Acceptance (DoD)
- **Measurement (not opinion):** table "isobath segments in PINNED / FREE-bucket / non-slivers" across ≥4 different
  charts (shallow + steep). Conclusion benign/harmful for PINNED — with skeptic-check of 2–3 slivers by hand.
- If PINNED prove harmful — separate sub-task (NOT contour insertion; possibly defold-by-Z §v2).
- Entry in DECISIONS: residue stopping criterion + why we don't touch PINNED.
- Project rule: benign/harmful conclusion — only on REAL charts, not fixtures (CLAUDE.md §Self-check).

## Clean-room notes
- Only measurement with existing isobath generator + classification — don't touch geometry core.
- Don't mix different sliver definitions (apex-pinned vs longest-edge-on-constraint) — measure the population
  you draw conclusions about.


## ✅ Completed (2026-06-23)
Commit 41db614. Verdict: PINNED residue benign on steep charts (0 strictly-intersecting), stopping criterion in DECISIONS. JOURNEY §48-49.
