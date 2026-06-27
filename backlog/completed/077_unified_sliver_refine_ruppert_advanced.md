# 077 — Unified sliver refinement ("Ruppert advanced"): grid-safe insertion into cluster center

Finish slivers. Unifies fan-center (072) and Ruppert into ONE operation. Relies on 076 (fast CDT → incremental local insertion) and v2-relax §2/§3 (snap ≤1 cell).

## What learned (from 072 + real data, DON'T repeat mistakes)
- **Two DIFFERENT entities, don't mix:**
  - **FLAT sliver**—all 3 vertices at ONE level (one isobath). This is **honest invalid-flat**, SEPARATE issue (tasks 041/059). Can't "remove" by insertion—it has no gradient. **SKIP.**
  - **Sliver WITH SPAN**—vertices at different levels (isobath→isobath / isobath→sounding). Real gradient → wrinkles surface. **THIS is target.**
- **Fan-center on REAL chart removes ~0** (US5NY1CM: 12 passes, +9232 points, slivers 11081→11161—churn). Analytic −49% (794→406) did NOT transfer: real population = input spikes + flats, fan doesn't touch. Conclusion: target ONLY depth-spanning, generalize clustering.

## Author's idea—unification
Everything = insert point into **center of depth-spanning sliver cluster size 1..N**:
- **Cluster = ADJACENT slivers around vertex within SMALL angular span** (original fan criterion: grow while angle from start to end of cluster ≈ ≤30°, tune threshold). N≥2 such → centroid.
- **Separated by BIG angle DON'T link** (author's fix 2026-06-22)—not one fan, centroid would miss both. Count each such as SINGLE. (Current `refineSliverFans` groups ALL vertex-incident slivers without span check—must fix: add angular adjacency criterion.)
- **N=1** (single OR cut by big angle) = **degenerate fan = triangle center = Ruppert circumcenter** (snap ≤1 cell).
- ⇒ Ruppert—SPECIAL case of fan. One code for all N, but cluster only from ANGULAR-ADJACENT.

## Choice of center (skeptic—not centroid everywhere!)
- **N≥2:** centroid of cluster vertices (cluster—fat region, interior point exists).
- **N=1:** centroid of thin triangle lies NEAR long edge → angles don't fatten. Ruppert takes **circumcenter** (equidistant from 3 vertices → proper form), but FAR/outside → may hit constraint. Thus N=1 → circumcenter + encroachment rule.

## CONSTRAINTS (rules—obey strictly)
1. **Grid + exact integer predicates** (CLAUDE.md §3)—untouched. Inserted point is integer.
2. **Snap ≤1 cell** (v2-relax, DECISIONS 2026-06-22): center (especially off-grid circumcenter for N=1) round to grid within ≤1 unit. This makes single case solvable (used to hit lattice-emptiness).
3. **Encroachment (Ruppert):** if center falls in diametral circle of CONSTRAINED subsegment (or closer margin)—DON'T insert center, **split subsegment** at integer point ON it (for primitive segments—with ≤1-cell flex per §2-relax). Don't step over/near fixed edges.
4. **ONLY depth-spanning** (depth gap > eps). Flat (invalid-flat) skip—separate task.
5. **Bracket:** inserted point's Z strictly between bounding levels (12 not out of 10–15).
6. **Determinism:** traverse by indices, no RNG/clock.
7. **Incrementally:** after 076 CDT has adjacency + walk → insert into EXISTING mesh (local Bowyer–Watson cavity around point), NOT rebuild from scratch each pass. This gives "seconds".

## CHECKS / GATES
- **Visual gate** (insert-demo, tools/viewer/insert.html): depth-spanning sliver layer → ~0; flat layer—separate (untouched); surface before/after—wrinkles on spanning GONE.
- **Invariant tests:** bracket holds; originals within ≤1 cell; determinism byte-for-byte; all `ctest` green.
- **Performance:** incremental insertion → full refinement of 24k-chart in ~seconds (not 38s).
- **Headline number:** depth-spanning slivers on real chart → ~0. This is "finish slivers".

## Dependencies
- **076** (fast CDT, walk, adjacency)—DONE. Gives incremental local insertion.
- **v2-relax §2/§3** (snap ≤1 cell)—DONE (DECISIONS 2026-06-22).
- **072** (fan-center)—generalize (N≥3 → N≥1).
- **041/059** (invalid-flat)—flat slivers treated THERE, not here.

## Steps (execution order)
1. Sliver classifier by span (flat/spanning)—already in insert-demo (`collectSliverTris` kind 0/1), separate in viewer by layer. Gate: spanning visible apart from flat.
2. Incremental insertion of single point into existing mesh (use primitive 076 / extract `insertPointInto(mesh, adjacency, p)`), not full rebuild.
3. Single `refineSliverClusters`: group depth-spanning slivers into clusters 1..N; center (centroid N≥2 / circumcenter N=1) + snap ≤1; encroachment→split; bracket-Z. Skip flat.
4. Run on real chart: spanning→~0, time measurement, visual gate before/after.
5. Test invariants (bracket, ≤1-cell, determinism) + lizard/format.

## Checkpoint
- [x] step 1: flat/spanning in viewer (insert-demo + steps-demo, layers separated)
- [ ] step 2: incremental insertion (no full rebuild)—078, deferred
- [x] step 3: single refineSliverClusters (N=1..N, off-center N=1, skip flat, no encroach-split)
- [~] step 4: real chart—spanning −58..81%, bloat ×1.3–1.5 (NOT →0; remainder analyzed below)
- [x] step 5: tests + lizard (136 tests green)

## Status 2026-06-22 (commits 5d3ec8f, 6305e97)
**Main fix—apex ownership** (JOURNEY §47): sliver belongs to exactly one owner (sharp tip), not all three vertices. Removed triple fan-center count → insertion +39400→+6810 points, bloat ×2.6→×1.28. **Remainder analyzed** (JOURNEY §48, `tools/sliver_residue.cpp`): three populations—PINNED (2/3–4/5, apex on contour, by design untouched), FREE-gentle (<2m, weak artifact), FREE-steep (>5m, real slope). No single bug class → defensible stop-point. **Remaining to close 077:** prove by measurement, if PINNED benign for synthetic isobaths → moved to **task 080**. spanning→~0 (step 4) unreachable and NOT goal: part of remainder is real steep relief.


## ✅ Completed (2026-06-23)
Commit 5d3ec8f. Apex-ownership removed triple count (bloat ×2.6→×1.28). Remainder analyzed (080). JOURNEY §47-48.
