# 081 — Robust flow routing: flats/cycles + thalweg tracking

- Stage: 4
- Module: GEOMORPH
- Complexity: hard
- Depends on: 026, 027
- Blocks: 028 (dispersal-area for flank ridge cleanup), full gate 027

## Problem (fixed by measurement, JOURNEY §51, commit a039bd9)
Accumulation in 027 (single-flow from 026) **does NOT trace thalweg** on analytic seabed. Two effects,
separated by numbers (`flow_accum_render` + analysis):
1. **Flat channel bed → cycles → sink.** 118 sink-faces (3% of 3530), **median 35 m from channel axis,
   61% within 60 m**. Low-gradient channel bed gives ambiguous steepest-descent — two faces "look at" each
   other → 2-cycle → Kahn doesn't emit → sink. Accumulation across bed does NOT flow, thalweg is "broken".
   This is flat-routing that spec 026/027 explicitly deferred to sub-task.
2. **Regional slope dominates small channel.** Base +y slope 0.018·1000=18 m ≫ channel depth 9 m, so global
   flow goes OFFSHORE (logA 8.44 at y<100 → 10.17 at y>900), high accumulation median 417 m from axis.
   Channel is only LOCAL depression, doesn't capture regional flow. This is correct hydrology, not a bug:
   global accumulation and local thalweg line are different things.

## Current state (what exists, what holds, what doesn't)
- **026 (`flow_direction.{h,cpp}`, commit 7dbd05d) — CLOSED.** Per-face anti-gradient + downstreamEdge
  (exit side — exact orient2d). Numbers are correct (flow converges to channel: flanks ±0.84/−0.92). 4 tests, gate.
- **027 (`flow_accum.{h,cpp}` + `channel_init.{h,cpp}`, commit a039bd9) — CORE CORRECT, DoD NOT achieved.**
  Invariants pass (conservation Σmouths=ΣΔ exactly, monotonicity, determinism, 9× basin concentration,
  channel threshold). Gate `gates/flow_accum_analytic.png` shows problem: 5 channels off-axis, 118 sink on-axis.
- Interestingly: sink-faces themselves trace channel bed (61% on-axis) — side indicator of thalweg.

## What to do (slice into sub-commits)
**Goal: accumulation/thalweg metric robust to flat channel bed, without raster filling.**
- **(a) Acyclicity by height.** Guarantee DAG: route flow in height order (process face only after all higher)
  OR catch 2-cycles/plateaus and resolve by deterministic tie-break. Goal — remove sink from continuous
  slope/bed (real-pit ≠ flat-cycle: keep true depression-basin as sink, resolve artifact flat-cycle).
- **(b) Flat-routing (Garbrecht & Martz 1997).** On flat/near-zero-gradient faces, direction is combination
  "away from higher" + "toward lower" (gradient by distance to flat-region borders), deterministically.
  Source: Garbrecht, J. & Martz, L.W. (1997), *J. Hydrology* 193:204–213, DOI:10.1016/S0022-1694(96)03138-1.
- **(c) Depression basins (real sink) — carving, NOT filling.** Spilling-saddle / ANUDEM descending-chain
  (spec §6.2): from sink to lower outlet via lowest saddle, lowering ONLY inserted nodes within tolerance,
  originals — zero tolerance, carved-depth in DEPARE-bracket. Filling forbidden (fine-grained bed,
  anti-conservative). Sources: Hutchinson (1989) ANUDEM; Lindsay (2016) least-cost breach.
- **(d) Thalweg line vs global accumulation.** To trace channel thalweg (local depression under regional
  slope) consider detrended/relative-accumulation OR rely on plan-curvature+local prominence (as in thalweg
  028) with dispersal-area as weight. Decide and fix in DECISIONS, how exactly we measure "thalweg" under
  dominant regional slope.
- Possible transition **single-flow → D-infinity** (Tarboton 1997, split to two lower edges): reduces
  2-cycles and dispersive jaggies. Evaluate as alternative to (a)/(b) — but this is 026 fix (downstream-split).

## Acceptance (DoD)
- On analytics: after routing **sink on continuous slope/bed → ≈0** (real-pit basins may remain, marked);
  accumulation/thalweg metric concentrates at channel axis (median offset of high-A or thalweg-faces to axis
  ≪ 115 m average; verify by numbers, not picture — §47).
- Gate updated, line of concentration visible at channel bed.
- Invariant tests: acyclicity (no sink on clean slope), conservation preserved, carving doesn't move original
  nodes (zero deviation) and keeps bracket, determinism.
- Project rule: stage doesn't exist without gate AND test.

## Clean-room
- Only published formulas (Garbrecht-Martz, Tarboton D∞, ANUDEM, Lindsay) — NOT code (TauDEM/RichDEM GPL).
  Exact predicates for signed decisions; original nodes immutable (carving moves only inserted, within
  tolerance, within bracket). Filling forbidden (spec §6.2). Spilling-saddle — topology, no elevation fix.

## Experiment findings (2026-06-23, sub-step "a")
Tried step (a) "acyclicity by height": downstream = deepest STRICTLY-deeper neighbor (D8, O'Callaghan-Mark).
Result on analytics, measured:
- **Cycles eliminated:** sink-from-cycles 118 → 0; on clean slope 0 false sink; depression-basin flagged
  correctly (real-pit semantics: down<0 AND no edge-boundary). Invariants hold (conservation, monotonicity,
  determinism). This is correct foundation.
- **BUT flat-problem not solved but exposed:** flat faces (bed, bank top) have no strictly-deeper neighbor
  and TERMINATE as "internal minimum" → **957 sink (27%!)**, median 74 m from axis. Before they hid in 2-cycles;
  now visibly but still NOT routed.
- Regional slope remains (top-A at 422 m from axis) — separate question (d).
**Conclusion:** strict-deeper alone insufficient (gate with 957 sink fails bar). Experiment rolled back (commit
027 clean). Need TRUE flat-routing: Garbrecht-Martz distance-to-lower — BFS-distance from flat face to nearest
"spill" (face with strict descent OR boundary), route flats by decreasing distance (acyclic, leads to exit).
This is sub-step (b), ~40 lines, do together with (a) for clean gate at commit. Only then commit.

## SOLVED (2026-06-23): Priority-Flood
Steps (a)+(b) resolved by replacing single-flow with Priority-Flood (Barnes 2014) + breach (Lindsay 2016):
every face drains to boundary, pits — via saddle, elevations untouched. sink 957→25, accumulation traces
channel axis (median 20 m). Detrending (d) NOT needed — correct routing funnels flow to valley. See JOURNEY §52,
DECISIONS, commit below. Remains optional: use drainage/dispersal-area as significance for line pruning 028
(Moretti-Orlandini) — separate task.


## ✅ Completed (2026-06-23)
Solved with Priority-Flood (see 027). sink 957→25, thalweg tracked. JOURNEY §50-52.
