# 200 — Relax locally inside the insertion loop (bring the code to BRIEF §1.1)

- Stage: 4 product surface
- Module: INTERPOLATE
- Size: at most one agent-day
- Depends on: —
- Blocks: #201
- Touches: src/interpolate/insert_scheduler.*, src/interpolate/local_relax.*, src/interpolate/tension_surface.*,
  src/cdt.*, src/densify.cpp, tests/
- Filed: 2026-12-14, split from #195
- Closed: 2026-12-14

## Goal
After each insertion and its local Lawson repair, relax the free heights in the touched neighbourhood; the
next candidate is chosen on the relaxed surface. No height bypasses the relaxation, and this mode has no
final global solve. Relaxation length is given in metres. Behind an opt-in flag; the product default does
not change (#161).

## What exists now

`InsertScheduler` with `SchedulerParams::localRelax` on runs one relaxation per insertion, after
`LiveCdt::insert` returned the new node and before `repair()` regenerates candidates:

1. `LiveCdt` grows a vertex incidence table, so the 1-ring of any vertex is walkable without rebuilding a
   DCEL; `vertexNeighbours(v)` returns the barrier-guarded ring with inverse-distance weights in world
   metres (wall break-lines and water↔land edges are never crossed, #130) in neighbour-coordinate order.
   `setDepth` refuses every index below `originalVertexCount()`: originals are pinned by the mesh itself,
   not by the caller's discipline.
2. `LocalRelaxer` (`src/interpolate/local_relax.*`) collects the neighbourhood — every vertex reachable
   from the new node within `localRelaxRadiusM` metres, converted through the chart `Quantizer` — and sweeps
   the free vertices' heights synchronously (Jacobi) on the inverse-distance Laplacian of that ring,
   clamping each settled height into the node's recorded chart bracket. Vertices outside the ball hold
   their current depth (Dirichlet boundary); free vertices without a bracket hold their proposal height.
3. `buildCanonicalEntry` and the bench's `buildScheduledMesh` return the scheduler's own TIN instead of
   calling `solveCanonicalProductHeights`: with the loop in charge there is no global solve.

Controls (parameter schema, `project:200`): `--sched-local-relax`, `--sched-local-relax-radius` (metres,
default 250), `--sched-local-relax-sweeps` (default 4). Candidate placement, spacing and the two evidence
sources are unchanged; only the surface the next candidate is proposed on changes.

Diagnose it from the CLI detail tail: `local-relax nodes N, written W, ball-max B, clamps C/T, max-shift M`.
`C` is bracket clamps over all sweeps, `T` the swept vertices that had no bracket (target 0), `M` the largest
|settled − proposal| of one written vertex. `InsertScheduler::nodeBrackets()` exposes the bracket each
written height was checked against; `stats().relax` carries the same numbers as a struct.

## Промер (measured 2026-12-14, Release, crossband_bench unless stated)

JP44MONC, hidden 10 m, fixed reference sample (11239.92, 11741.07), `--holdout-records` row `dev`:

| budget | global solve | loop relaxation |
|---|---:|---:|
| 4093 | 1181.26 | 1181.26 |
| 4094 | 1181.26 | 1181.26 |
| 4095 | 1181.26 | 1181.26 |
| 4096 | 1181.26 | 1181.26 |
| 4097 | 1181.26 | 1181.26 |

The reference sample does not separate the modes: the reconstructed 10 m branch is absent near it in both,
so the distance is to the same far segment (`gates/200_local_relax_jp44.png`). Elsewhere the loops differ —
242 of 12 963 common reference samples move at budget 4094, among them median 7.39 m, p95 43.41 m, max
62.79 m at (22996.5, 13534.9) (`gates/200_local_relax_jp44_spread.png`). Loop relaxation per chart at budget
4094: JP44MONC 124 349 relaxations, ball-max 364; GR4APP12 11 608, ball-max 20; AU439145 8 948, ball-max 301.

Product CLI `leadline densify --surface canonical`, Release wall time on this box, one run each:
GR4APP12 9.16 s (global) → 8.31 s (loop), peak RSS 109 MB → 105 MB; AU439145 62.24 s → 49.06 s,
540 MB → 476 MB. A repeat run of the GR4APP12 loop surface is byte-identical (`sha256 64020d4c…`).
`densify invariants: dangling_interior_ends=0 isobath_on_land=0` on both charts in both modes; Debug
`ctest` 3/3 (524 unit tests) green; `scripts/lint.sh` green.

## Done when
Flag, tests and gate image exist; Debug ctest green. Which mode gives better isobaths is #201, not this
ticket. Stop at one agent-day.
