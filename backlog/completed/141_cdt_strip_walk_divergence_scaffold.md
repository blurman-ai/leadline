# 141 — delaunayConstrained strip-walk diverges on the soundings-free v2 scaffold (bad_alloc)

**Status:** completed · **Found by:** #140 Fable acceptance, 2026-07-18 · **Blocks:** #140's A==B промер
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

---

## DONE (2026-12-08)

### How it works

The first hypothesis in §3 was too local. The strip walk did not start cycling inside an otherwise valid
mesh: the initial Bowyer–Watson super-triangle was too close to the data, so triangles near the lower
convex-hull rim were missing after the super-vertices were removed. On the committed 102-node scaffold
fixture the legacy unconstrained build has **156 faces**; full hull coverage for 102 nodes with 15 hull
vertices is **187 faces**. Around vertex 9 there is then no incident triangle whose opposite edge is
properly crossed by constraint `9 -> 10`, `findEntry` returned the empty `Entry{}`, and the old code
continued with triangle index `-1` (release builds could then allocate without bound; Debug builds can
abort inside the vector bounds assertion).

The fix is deliberately lazy:

1. `delaunayConstrained` first builds exactly the historical scale-1 super-triangle. Inputs whose walks
   already completed keep byte-identical output.
2. `walkStrip`/`collectStrip` now turn structural corruption into a bounded internal `StripWalkError`:
   no proper entry triangle, reaching the mesh boundary before the endpoint, crossing more triangle
   slots than the mesh contains, or a collinear apex outside the constraint span. The betweenness check
   for a collinear split vertex is now mandatory.
3. Only `StripWalkError` makes the constrained build retry with an exact super-triangle enlarged by
   scale 100, then 1024. Scale 100 is the smallest decade measured to cover the v2 hull rim; 1024 is
   deterministic headroom.
4. `inCircle` keeps the existing exact `__int128` fast path inside its proven coordinate box. Outside
   that box it uses an in-project exact signed 256-bit sign-magnitude implementation, so enlarging the
   super-triangle does not reintroduce floating-point or overflowed predicates. No external dependency
   was added.

Collinear constraint splitting no longer uses recursive calls. `insertConstraintEdge` keeps an explicit
LIFO frontier, pushing the right piece before the left piece so valid inputs retain the old depth-first
piece order. The recorded split depth is bounded by the vertex count; exceeding it throws the same
constraint-naming `StripWalkError` instead of relying on native stack growth.

The public unconstrained `delaunay` entry point intentionally remains the legacy scale-1 build. The
rescue is in the constrained path because the strip walk is the witness that hull-rim contamination
affects the requested output. A global eager rebuild was measured and rejected for this ticket: it did
cover the hull, but changed the already completing `verif_gate` scaffold thalweg from 914 to 973
segments, violating DoD 3.

### What controls it

There is no user-facing knob. The retry ladder is fixed and deterministic: `1 -> 100 -> 1024`.
Diagnostic logging is controlled by the existing `LL_LOG` mechanism; `LL_LOG=CDT` reports a retry such
as:

```
[CDT] strip walk failed at super-triangle scale 1: delaunayConstrained: strip walk failed: no incident triangle properly crosses the segment for constraint v9(527500,67959)-v10(635000,69975); retrying larger
```

If every scale fails, the final `StripWalkError` reaches the caller with the constraint indices and grid
coordinates. A future topology cycle is bounded by the mesh slot count, and collinear splitting is
bounded by the vertex count; both fail instead of eating RAM or native stack.

### What it connects to

- `src/cdt.cpp`: super-triangle construction, strip-walk failure detection, lazy retry ladder, bounded
  split frontier.
- `src/predicates.cpp`: exact wide `inCircle` fallback used only outside the `__int128` fast-path box.
- `src/geomorph/skeleton.cpp::thalwegFromChart`: the soundings-free scaffold path that exposed the
  defect.
- `tools/dredged_axis_gate.cpp`: the #140 Block S/G промер unblocked by this fix.
- `tests/cdt_test.cpp::cdt_v2_scaffold_strip_entry_regression` and
  `tests/fixtures/synthetic/cdt_v2_scaffold_nodes.txt`: committed regression fixture (102 nodes plus
  constraint `9 10 0`).
- `tests/predicates_test.cpp::incircle_exact_beyond_fast128_range`: direct wide-predicate sign checks.
- `tests/insert_scheduler_test.cpp::live_cdt_hull_chain_construction_is_bounded`: the reconstructed #153
  scalloped-hull chain regression for batch `delaunayConstrained` and `LiveCdt` initial construction.

### Diagnostics

Negative control on base commit `1adc1722738a348028460ad56731c62af0c99e9d`: the same fixture probe in
the Debug build, under a 1 GiB address-space cap, aborts with the vector bounds assertion before any
successful insertion (exit 134 in this environment; the original release symptom was unbounded growth to
`bad_alloc`). After the fix the same probe exits 0 and prints:

```
faces 156
ct faces 187 constraints 1
```

`faces 156` is the deliberately unchanged legacy unconstrained build; `ct faces 187` is the rescued
constrained mesh covering the hull and containing the inserted constraint.

DoD evidence on this branch:

1. Regression fixture + test: `ctest` passes all tests (Debug). The fixture is committed at
   `tests/fixtures/synthetic/cdt_v2_scaffold_nodes.txt` and the test asserts successful insertion,
   187 faces, edge presence, and CCW faces.
2. `./build/debug/dredged_axis_gate v2` exits 0, prints `KILLB nonterminating=0`, Block S
   (`S polylines=1`, first polyline 7 vertices, length 628.0 m), and Block G
   (`|A|=22 |B|=22 |A∩B|=15 |A\B|=7 |B\A|=7`).
3. Existing valid-walk users are byte-identical against a Debug build of base commit `1adc172`:
   - `verif_gate` stdout SHA-256 `0f58e5497094a4d2aa2ffd5d780d066626205c1d9598beecb1360a3395264831`;
     stderr SHA-256 `def42a6ca93c3a3df3956f5df2e9e550227a3f019c3bc43a7aa4d38612319b27`. In particular
     `thalwegSegs=914`, `on-axis=70`, `off-axis=17` in both builds.
   - viewer `probe_scene.js` SHA-256
     `d9d02fc60fd7e263852b6e47adac69a978453a6d44486729838f884707ee797d` in both builds; this includes the
     `thalweg/scaffold` layer. No new gate image is needed because the visual layer is byte-identical.
4. `scripts/lint.sh src/cdt.cpp src/predicates.cpp tests/cdt_test.cpp tests/predicates_test.cpp`
   is clean; after the §5 tail the same command plus `tests/insert_scheduler_test.cpp` is clean.

Additional §5 evidence after merging the updated master DoD:

5. **#153 scalloped-hull chain.** The original random fixture was never committed, so the regression
   reconstructs it from the #153 session log: the same `std::mt19937_64(153)` stream of 2000 nodes used
   by the LiveCdt tests, with the 31 leftmost vertices chained in x order to make 30 constraints. The
   test pins the first constraint as `945 -> 1139`, so generator drift is visible. Negative control:
   the same reconstructed input in the pre-fix Debug build aborts under a 500 MiB cap with the vector
   bounds assertion (exit 134 here; the #153 Release symptom was the 23.8 GB kernel kill). On this
   branch `delaunayConstrained` succeeds with 3978 faces and 30/30 constraints; `LiveCdt` initial
   construction succeeds with the same 3978 faces. `/usr/bin/time -v` on the equivalent probe measured
   0.06 s / 5372 KiB peak RSS for batch construction and 0.05 s / 5376 KiB for LiveCdt. With
   `LL_LOG=CDT`, scales 1 and 100 both report the named constraint
   `v945(-399701882,72805995)-v1139(-399550105,-358661903)` before scale 1024 succeeds. The committed
   test is `live_cdt_hull_chain_construction_is_bounded`.
6. **Guard inheritance.** `walkStrip` itself carries the strip-length and boundary guards;
   `insertConstraintEdge` itself carries the bounded split frontier. `LiveCdt::initLive` constructs its
   initial mesh by calling `delaunayConstrained`, `buildMeshFromCdtInput` does the same for the Stage-4
   product mesh, and `tension_surface.cpp` uses `delaunayConstrained` for each ODT relaxation mesh and
   for the final dense TIN cache. Those paths therefore inherit the guard rather than relying on a
   caller-side workaround. Valid-walk byte-identity evidence above was re-run after this tail and the
   master merge; the hashes remained unchanged.
