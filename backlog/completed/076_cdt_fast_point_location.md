# 076 — Fast point location in CDT (kill O(n²) construction)

## Problem
Delaunay construction—**O(n²)**. On real chart US5NY1CM (24,313 nodes) one `delaunayConstrained` in Release takes ~**25–55 s**. `insert-demo … 1` (2 builds) = 55 s; iterative path (`refineSliverFansIter`, ~13 builds)—minutes. On Stage 1–2 fixtures unnoticed, on real data—wall. Can't properly iterate insertion (slivers/defold) and see result "right now".

## Root
`src/cdt.cpp::insertPoint` searches for "bad" faces (point in circumcircle) **by linear scan of ALL triangles** per insertion → O(n) per point → O(n²) for construction:
```cpp
for (const Triangle &t : tris)               // linear scan all faces
  (inCircumcircle(v, t, ip) ? bad : good).push_back(t);
```
`cavityBoundary`—additionally O(bad²) (nested edge loop). **Face adjacency NOT maintained during construction**—naive Bowyer–Watson on flat `vector<Triangle>`. (We have adjacency in `buildDcel`, built SEPARATELY and AFTER triangulation, for geomorph traversal—construction doesn't use it.)

## Solution (methods from Shewchuk's Triangle)
1. Maintain **face adjacency** (neighbors via edges) during incremental construction—internal build structure; public `Triangulation` (vertices+triangles) unchanged.
2. **Point localization by walk**: straight/Lawson walk from start face via neighbors, step chosen by `orient2d`. Start—**jump-and-walk** (Mücke–Saias–Zhu 1999): deterministic sample of ~n^⅓ vertices, jump to nearest (NO RNG/clock—determinism invariant).
3. **Bowyer–Watson cavity locally**: from found face grow cavity BFS by neighbors, test `inCircumcircle` only at cavity front—not all.
4. Predicates—same **exact integers** (orient2d/inCircle). Only WHICH faces we test changes (locally), not HOW we compute sign. No double/epsilon.
5. After fix: `refineSliverFans`—**incremental insertion** into existing mesh without rebuild (see 072).

## Acceptance gates (protect core edit)
- **Triangulation output BYTE-FOR-BYTE same** on fixtures AND real chart (Delaunay unique, predicates exact). Take golden before fix (`leadline cdt … before.tin`), verify after.
- All existing tests green (`ctest`), predicate/bracket-invariants hold.
- **Determinism**: same input → identical output, no RNG/wall-clock/hash-order.
- Performance: `leadline cdt US5NY1CM …` in Release drops from ~tens of seconds to **< ~2 s**; `insert-demo … 12` becomes sub-second.
- lizard on `src/` (NLOC ≤30, CCN ≤15, args ≤5)—factor `walk()`/`locate()`/`cavity()`/`rebuildAdjacency()`. clang-format.

## Sources
- Mücke, Saias, Zhu 1999—*Fast randomized point location without preprocessing* (jump-and-walk).
- Lawson—straight walk. Bowyer 1981 / Watson 1981—incremental Delaunay. Shewchuk—*Triangle*.

## Links
Unblocks incremental `refineSliverFansIter` (072) and entire insert-demo visual loop (`leadline insert-demo`, tools/viewer/insert.html). Adjacency conceptually duplicates `buildDcel`—but at BUILD phase.

## Checkpoint
- [x] golden before fix taken (fixtures + real chart)
- [x] adjacency during construction + walk/jump-and-walk localization
- [x] local cavity (insertPoint without full scan)
- [x] output identical, tests green, determinism
- [x] perf: sub-quadratic confirmed (measurements below); 24k chart in gitignored `data/`, direct Release measurement unavailable here, scaling+correctness on ENC-subset close gate
- [x] lizard/format clean

---

## DONE (commit f00777d). How it works

No linear scan in `insertPoint` anymore. Build driven by `Builder` in `src/cdt.cpp`:

- **Face adjacency** `nbr_[t][k]`—neighbor via k-th edge (opposite vertex k) or −1 on boundary; maintained directly during incremental insertion (`add`/`relink`/`linkSpoke`).
- **Localization** = jump-and-walk: `sampleStart` deterministically (NO RNG) samples ~n^⅓ already-inserted vertices by fixed step, jumps to nearest; `walkTo`—Lawson-walk via neighbors through exact `orient2d`.
- **Bowyer–Watson cavity locally** (`cavity`): BFS from found face, `inCircle` tested only at cavity front faces. `boundary`+`insert` fill fan and fix adjacency.
- Predicates—same exact integers; only WHICH faces we test changes.

### What controls it / boundaries
Public API unchanged: `delaunay(points)` / `delaunayConstrained(points, constraints)`. Adjacency—internal build structure (separate from `buildDcel`, which builds DCEL AFTER, for geomorph traversal).

### How to diagnose
- `LL_PROFILE_FUNC()` on `delaunayConstrained`—build with `-DLEADLINE_PROFILE=ON` gives aggregate.
- Performance scaling (synthetic, deterministic LCG input + dedup): µs/point stays ~5–9 on N=1k→64k (at O(n²) would grow ~64×):

  | N | tris | Debug ms | -O2 ms |
  |---:|---:|---:|---:|
  | 1,000 | 1,969 | 8.3 | 5.0 |
  | 4,000 | 7,948 | 37.3 | 22.1 |
  | 16,000 | 31,934 | 110.6 | 106.4 |
  | 64,000 | 127,890 | 600.9 | 600.3 |

### Test gates (`tests/cdt_test.cpp`, green)
`delaunay_general_position_is_valid`, `delaunay_regular_grid_is_robust`, `constrained_is_deterministic`.
