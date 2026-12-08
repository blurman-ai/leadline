# 141 — delaunayConstrained strip-walk diverges on the soundings-free v2 scaffold (bad_alloc)

**Status:** new · **Found by:** #140 Fable acceptance, 2026-07-18 · **Blocks:** #140's A==B промер
re-run (Block S/G of `tools/dredged_axis_gate.cpp`), and therefore #139's resumption path through
chart-only axis recognition. · **Severity:** production geometry core (`src/cdt.cpp`), but the
triggering input so far exists only on the #120 scaffold path (`thalwegFromChart`) — the product
mesh of the same chart builds fine.

## 1. Symptom

`thalwegFromChart(buildLabScene("v2").mesh.chart)` never returns: memory grows without bound until
`std::bad_alloc` (~13 s to exhaust a 2 GiB RLIMIT_AS ceiling; same wall time at 1 GiB and 3 GiB →
exponential/unbounded growth, not slow progress). `LL_LOG=SKELETON` shows the scaffold log line
(`skeleton.cpp:413`) is never reached — the blow-up is inside the scaffold CDT build, before any
skeleton/pocket logic runs.

## 2. Minimal repro (промер-verified 2026-07-18, scratch probe against leadline_core)

```
LabScene sc = buildLabScene("v2");
SparseChart scaffold = sc.mesh.chart;
scaffold.soundings.clear();                       // the #120 scaffold move
CdtInput in = cdtInputFromChart(scaffold);        // 102 nodes, 94 constraints
delaunayConstrained(in.nodes, {in.constraints[9]}); // ONE constraint -> bad_alloc
```

- Constraint #10 (index 9): grid u=(527500,67959) → v=(635000,69975), world
  (527.50, 67.96) → (635.00, 69.97) — a ~107 m contour chord at the CHANNEL MOUTH, along the
  hull's low-y rim (coastY=70, channelX0=520).
- It diverges **alone on the pristine 102-node Delaunay** — no prior insertions needed.
- Plain Delaunay of the same 102 nodes: OK (156 faces).
- Prefix-scan k=1..9 all insert cleanly AND pass mesh invariants (no edge with >2 incident
  triangles, no zero-area faces) — the walk enters a valid mesh and never comes back.
- Zero scaffold nodes are exactly collinear (orient2d==0) with the segment — the `side==0` split
  branch is NOT the trigger here.
- NOT crossing constraints: those THROW (`cdt.cpp:441`, task #129), and the product build of the
  SAME chart (231 nodes, soundings present) inserts all 94 constraints fine — the sounding nodes
  mask the defect by changing the walked triangulation.

## 3. Where to look

The only unbounded allocation on the path is `walkStrip`'s `while (true)` (`src/cdt.cpp:517`):
every iteration pushes into `crossed`/`left`/`right`; if `neighborAcross` cycles instead of
advancing to `seg.v`, those vectors grow to GiBs — exactly the observed bad_alloc. Suspect the
walk's behaviour where the strip runs along/near the convex-hull boundary (the diverging chord
hugs the hull's low-y rim; hull edges have a single incident triangle). Fix belongs in cdt.cpp
robustness (e.g. termination guard: a strip can never legitimately cross more than the current
face count — assert/throw instead of looping), plus the actual walk-cycle root cause.

Also note (§2a of #140): `walkStrip`'s `side==0` branch takes ANY collinear apex as a split vertex
without checking betweenness — not this repro's trigger, but a latent divergence of the same
family (collinear-but-outside apex → non-shrinking recursion in `insertConstraintEdge`).

## 4. Промер / DoD

1. A regression test (fixture: the 102-node scaffold node set + constraint #10, committed under
   `tests/fixtures/`) that today reproduces the divergence and after the fix asserts successful
   insertion — plus a termination guard so ANY future cycle fails fast with a diagnostic instead
   of eating RAM.
2. `thalwegFromChart(buildLabScene("v2").mesh.chart)` returns; `tools/dredged_axis_gate v2`
   prints Blocks S and G (KILLB nonterminating=0) — the #140 A==B промер becomes answerable.
3. Existing thalweg users unchanged: `verif_gate` numbers and viewer thalweg layer byte-identical
   on their current inputs (the fix must not alter valid-walk results).

## 5. Second reproducer and severity (added 2026-12-09, #192 audit)

The same family hit the product path independently in #153 (2026-12-03,
`backlog/completed/153_canonical_adaptive_insertion_scheduler.md`, "The OOM"): a random `LiveCdt` fixture
chaining 30 constraints along the left edge of the point set (x order) runs outside the scalloped convex
hull of the unconstrained mesh; `insertConstraintEdge` never terminated and grew to **23.8 GB** before the
kernel killed `leadline_tests` — taking the author's other processes (`zcode-cli`, `node`) with it. The plain
`delaunayConstrained` segfaults on the same input under a 2.5 GB cap. #153 worked around it in tests (interior
chain) and promised "its own ticket" — this is that ticket.

So this is not scaffold-only: any constraint that runs along or outside the hull can hang the product build.
Until fixed, every test/lab run stays capped (`ulimit -v 4000000; timeout 900`), per #153.

Additional DoD:
4. A second regression test from the #153 hull-chain fixture: the build either succeeds or fails fast with a
   diagnostic naming the constraint — never unbounded memory.
5. The termination guard (strip length ≤ current face count, recursion depth bounded) lives in
   `walkStrip`/`insertConstraintEdge` themselves, so `LiveCdt`, `delaunayConstrained` and `tension`'s dense
   TIN build all inherit it.
