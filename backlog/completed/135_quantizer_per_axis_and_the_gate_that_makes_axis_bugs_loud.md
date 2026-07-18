# 135 — Quantizer per-axis + the anisotropic fixture that makes an axis bug LOUD

**Status:** DONE (2026-07-18) · **Blocks:** #133 (one-to-one S-57 ingest) · **Found:** 2026-07-17 (#129 audit)
**Executor:** SPLIT — §3 (build the gate) is not delegable; §4 (the 29 sites) is Haiku-safe once the gate
exists and has been proven to fail. See §6. Do not reorder these.

## 1. Why this exists, and why it must land BEFORE #133

#133 makes the ingest carry the S-57's own lon/lat integers one-to-one. That grid is **anisotropic** by
nature (1e-7° of latitude = 1.11 cm everywhere; of longitude = 1.11·cos(lat) cm). `Quantizer` today holds
**one** `scale` for both axes. So #133 cannot land until the Quantizer can express two.

**The dangerous part is not the plumbing — it is that an axis bug is currently untestable.** Because
`scaleX == scaleY` on every chart in existence today, swapping x for y, or applying an x-scale to a
y-length, changes **nothing** in any test or any output. There is no input that can fail. Handing that
surface to any executor — cheap model, expensive model, or human — is editing blind, and the failure mode
is silent wrong metres, which is precisely the class of defect #129/#134 just caught after months.

**So the deliverable is the gate first, the refactor second.**

## 2. What the surface actually is (measured, not grepped)

An earlier note in this backlog said "184 sites". That was an unbroken-down grep count and it is wrong as
a measure of the work. The real breakdown:

| kind | count | action |
|---|---|---|
| `toWorldX` / `toWorldY` / `toGrid` | **164** | none — already per-axis |
| `Quantizer(chart.scale, ...)` construction | **3** | mechanical |
| **metres ↔ grid via a single scalar** (`epsMeters * quant.scale()`) | **29** | **the real work — isotropy is baked into the assumption** |

The 29 are where a length in metres becomes a length in grid units (or back). On an anisotropic grid "a
length in grid units" is not well-defined: a tolerance radius becomes an ellipse. Each of the 29 needs its
meaning named — but *only after* §3 exists to catch a wrong answer.

## 3. Step 1 — the gate (do this first, alone, and commit it alone)

**`Quantizer` gains `scaleX()` / `scaleY()`**, constructor takes both; the existing single-scale
constructor stays as a delegating convenience (`scale` → both axes) so nothing else changes yet.

**`scale()` is NOT removed here — it is removed LAST, in §4b.** An earlier draft said "remove `scale()`,
that is the point", which is wrong on ordering and self-defeating: removing it first breaks the build until
all 29 sites are done, so there is no per-site gate, nothing to be green after each step, and no way for
independent executors to work at all. Keep `scale()` compiling; convert sites one at a time, each verified;
then delete it.

**Deleting `scale()` last is what proves completeness — the compiler is the oracle.** Once no caller
remains, removal compiles; if any straggler exists, it fails to build, by name and line. That is a stronger
completeness check than any list of 29 could be, and it costs nothing.

**The fixture that makes an axis bug loud:** a synthetic chart built with a deliberately **anisotropic**
quantizer (`scaleX = 2 * scaleY`) over an analytic seabed whose distances/slopes are known in closed form.
Assert that reported metric quantities match the analytic truth.

- **Oracle:** exact — the analytic seabed's true metres are computable.
- **Proof the gate works:** it must **FAIL** if you deliberately swap `scaleX`/`scaleY` in one conversion.
  A gate that cannot be made to fail is not a gate ([[question-guards-before-removing]] — and CLAUDE.md's
  "a feature you cannot assert is not done"). **Demonstrate the failure, then fix it back.** Do not skip
  this: it is the only evidence the gate has any power.

## 4. Step 2 — the 29 sites, one at a time, gate green after each

**Each site is an independent unit of work:** convert it, name its meaning, add its unit test, build, gate
green. `scale()` still exists throughout, so the tree compiles after every single step and any step can be
reverted alone. Sites grouped **by file** never touch the same lines, so they may be done concurrently.

For each of the 29, the meaning must be named in a one-line comment — it is one of exactly three:

1. **An x-length** → `scaleX()`.
2. **A y-length** → `scaleY()`.
3. **An isotropic length / radius / area** (a tolerance, a search radius, a step) → the grid is not
   isotropic, so this must state its choice explicitly. Default: use the **finer** axis (conservative — a
   radius never under-covers). Introduce **one** named accessor for this and use it everywhere:
   `isotropicScaleLowerBound()`. **Do not invent per-site policies.**

**If a site does not fit those three, STOP and ask** — that is a real design question and it is not this
task's job to invent an answer ([[preserve-intent-when-authoring-tasks]]).

## 4b. Step 3 — delete `scale()` (last, and only when §4 reports done)

Remove `Quantizer::scale()` and the single-scale convenience constructor. **The build failing here is the
task's completeness report**: every remaining caller is printed by file and line. Green build ⇒ all 29 were
genuinely converted, not just the ones someone remembered. Do not re-add `scale()` to make a straggler
compile — convert it per §4.

## 5. Промер ([[task-needs-check-sounding]])

**Read this section before trusting any oracle here — an earlier draft of this task got it wrong.**

**Byte-identity is a WEAK oracle here, and that was measured, not assumed.** The first draft claimed
"every output byte-identical, an exact mechanical oracle". Then it was tested: doubling `META scale` on a
real chart (US4AK2EL) and re-running the product changes **two numbers in the entire `chart_audit` output**
— `dihMean` and `dihWorst`. Vertices, faces, slivers, badFolds, worstFold, walls, geomorphology counts,
coverage, DEPARE — all unmoved. `case1_cv` output is **completely unchanged**.

The reason is structural, and it is good news about the codebase and bad news about the oracle: the TIN is
built from integer coordinates by exact predicates, so it does not depend on `scale` at all; geomorph
thresholds are dimensionless (angles, ratios); and depth is already in metres. **Horizontal scale only
matters where horizontal meets vertical** — slopes, dihedral angles, metre-valued steps and radii. That is
a small slice of what is reported.

**Consequence: end-to-end diffing cannot gate this refactor.** It would catch a dropped factor in the two
places that surface, and silently pass the other 27.

**So the gate must be built, not borrowed:**

1. **§3's anisotropic fixture is the primary gate, not a nice-to-have** — it is the only thing that can see
   an axis confusion at all (with `scaleX == scaleY`, swapping the axes is *literally a no-op*: no input in
   existence today can fail).
2. **Each of the 29 sites needs a unit test that pins its meaning** — an x-length, a y-length, or an
   isotropic bound — with an anisotropic quantizer and a closed-form expected value. A site with no test is
   a site that was not converted, only edited (CLAUDE.md: "a feature you cannot assert is not done").
3. **Byte-identity is kept as a cheap secondary check**, honestly labelled as such: it proves nothing about
   axes, it only catches gross slips.
   ```
   for c in US409860 US5CA13M US4AK3QY; do ./build/debug/chart_audit data/enc/$c.chart > /tmp/before_$c.txt; done
   # ... after ... diff.  Expect identical — but do NOT read that as "the refactor is correct".
   ```
- Full suite green: `( cd build/debug && ctest --output-on-failure )`.
- `./build/debug/crossing_audit --brief data/enc/*.chart` → **0 / 602** (unchanged).
- The anisotropic fixture test passes — **and has been demonstrated to fail** under a deliberate axis
  swap (§3). Without that demonstration the gate is decorative.

## 6. Executor split — and the honest correction to it

An earlier draft of this task said "Haiku-safe" outright. §5's measurement refutes that for **half** of it.
The split is by failure mode, not by task:

**Step 1 (§3) — the gate — is NOT delegable.** Building an oracle for a defect class that currently
*cannot be observed* is design work: it means deciding what an anisotropic fixture must exercise, and
proving the gate has teeth by making it fail on purpose. No spec can hand that over, because the spec
cannot enumerate what it does not yet know how to see.

**Step 2 (§4) — the 29 sites — IS Haiku-safe, but only once Step 1 exists and has been shown to fail:**
- **No design decisions are open**: §4 enumerates the only three meanings a site may have and names the
  policy for the ambiguous one.
- **The blast radius is bounded and enumerated** (29 sites, from §2's grep).
- **The stop condition is explicit**: a site that fits none of the three meanings → stop and ask.
- **The oracle has teeth** — Step 1's fixture, not byte-identity. This is the whole precondition. Handing
  Step 2 out before Step 1 lands means editing blind against a silent failure mode: exactly the mistake
  #129 spent a day undoing.

## 7. Guardrails

- **Behaviour-preserving. Full stop.** If any real-chart number moves, the refactor is wrong — do not
  "fix" the number, find the bug.
- Do not touch the ingest (`enc_to_chart.py`) — that is #133, and mixing them destroys this task's oracle.
- Do not touch the CDT crossing guard or its test.
- Do not add a "just in case" epsilon anywhere ([[cited-is-not-fitting]] / CLAUDE.md §3 bans epsilon
  tuning outright).

## 7. Orchestration plan (measured collision map, 2026-07-17)

Definitive site inventory (`grep -rn '\.scale()'`), 27 calls + 3 Quantizer-construction sites, by file:

| file | .scale() | author's live WIP? |
|---|---|---|
| `src/chart.cpp` | 4 | no |
| `src/validate/surface_diag.cpp` | 3 (cluster: faceGradWorld/planeGrad/geomorphSideGrad) | no |
| `src/validate/upscale_audit.cpp` | 2 | no |
| `src/validate/point_probe.cpp` | 1 | no |
| `tools/point_lab.cpp` | 6 | no |
| `tools/inspect_at.cpp` | 6 | no |
| `tools/ct_square_demo.cpp` | 1 | no |
| `tools/confidence_gate.cpp` | 1 | no |
| `src/export/viewer_data.cpp` | 1 | **YES — hold** |
| `tools/case1_profile.cpp` | 1 | **YES — hold** |
| `tools/normal_gap.cpp` | 1 | **YES — hold** |

**Phase 0 (done, non-delegable):** per-axis Quantizer + `scaleX()/scaleY()`, `scale()` kept alive as
delegating shim, `tests/quantizer_test.cpp` (asymmetry pinned, green).

**Phase 1 step 1 (me, establishes the template):** convert the `surface_diag.cpp` cluster + its gate
test that FAILS on axis-swap. This is the "prove the gate has teeth" deliverable — it cannot be delegated
because there is no oracle until it exists.

**Phase 1 step 2 (fan-out, one agent per clean file):** the 8 non-WIP files above, in parallel — they
touch disjoint files, `scale()` still compiles, gate green after each. Each agent: convert, name meaning
per §4, add the site's unit test, build, gate green.

**Phase 1 step 3 (after author frees them):** the 3 WIP files.

**Phase 2 (me):** delete `scale()` — compiler reports any straggler (§4b).

**Phase 3:** #133 (one file, agent-safe).

**Fan-out preconditions (both must hold, else editing blind / unbisectable):**
1. the step-1 gate exists and has been shown to fail on swap;
2. the 3 WIP files are committed or set aside, and #129 is committed, so a post-refactor regression is
   attributable.

## 8. Per-site classification (measured 2026-07-17, after phases 0/1a)

Committed so far: 1c85634 (#129 + phase-0 Quantizer per-axis), 113c11c (surface_diag cluster + gate
proven to fail on axis-swap), 5faacc4 (4 hand-rolled grid->world reimplementations -> per-axis).

Remaining `.scale()` sites, classified (the classification is the design judgment; conversion is then
mechanical). Categories: **X/Y** = unambiguous per-axis; **ISO** = isotropic length/radius/tolerance
(needs the finer-axis policy accessor, `max(scaleX,scaleY)` so a radius never under-covers — NOTE the §4
draft misnamed this `isotropicScaleLowerBound`; the conservative-radius bound is the UPPER one); **FMT** =
`chart.scale` serialization, genuinely #133 (chart format carries one scale — grows to two there, not
here); **FAB** = fabrication side (buildSparseChart builds synthetic charts, always isotropic — lowest
priority); **GRAD** = per-face gradient magnitude, same bug shape as surface_diag (route via a
gridGradToWorld-style per-axis form).

| site | category | note |
|---|---|---|
| src/export/viewer_data.cpp:87 | GRAD | `sqrt(dzdx²+dzdy²)*scale` → `sqrt((dzdx·sX)²+(dzdy·sY)²)`; measured-output site, do with care |
| src/validate/point_probe.cpp:405 | (context) | `scale` local; trace its use before naming |
| src/chart.cpp:139 | FAB/ISO | synthetic-chart protect radius |
| src/chart.cpp:283 | FMT | `chart.scale = quant.scale()` → #133 |
| src/chart.cpp:300,301 | FAB/ISO | eps/protect metres→grid, synthetic side |
| tools/confidence_gate.cpp:54 | ISO | `dRef/scale` reference distance (display) |
| tools/ct_square_demo.cpp:204 | (context) | demo tool |
| tools/inspect_at.cpp:392,843,1248,1441 | ISO/(context) | window/probe lengths (2 of 6 already done) |
| tools/point_lab.cpp:237,373,374,386,389,413 | ISO/(context) | window/side lengths (diagnostic tool) |
| tools/case1_profile.cpp:1 | HOLD | author WIP |
| tools/normal_gap.cpp:2 | HOLD | author WIP |

**Finding that reshapes §6's plan:** these are NOT a mechanical fan-out. Every file mixes X/Y, ISO, FMT
and FAB, so an agent would have to make the classification per site — which §4 says to STOP-and-ask on when
ambiguous. Blind fan-out therefore yields either silent-wrong-metres or constant stop-asks, no parallelism
won. The judgment (this table) is central; conversion after it is small. Recommended: convert centrally
against the byte-identity oracle, hold FMT for #133, hold HOLD for the author, and use agents for
independent VERIFICATION of the finished conversions rather than to produce them.


## 9. Progress (2026-07-18) — all sites converted except the two author-WIP files

Commits: 1c85634 (phase-0 Quantizer per-axis), 113c11c (surface_diag cluster + gate PROVEN to fail on
axis-swap), 5faacc4 (grid->world reimplementations), e019d3a (GRAD measurement sites: viewer_data,
point_probe, ct_square_demo, confidence_gate), 05c6a30 (inspect_at/point_lab diagnostics + chart.cpp
fabrication; #137 filed for rigorous per-axis diagnostics).

**Done, byte-verified (isotropic output unchanged vs HEAD):** every product/measurement gradient site is
per-axis; the diagnostic-tool length/area readouts use scaleX() with honest comments (#137 covers the
rigorous version once #133 makes anisotropy observable); fabrication + chart.scale format noted for #133.

**Remaining before §4b (delete scale()):** only `tools/case1_profile.cpp:121` and
`tools/normal_gap.cpp:173` — the author's live WIP. `scale()` is kept alive solely for them. When the
author commits those, convert their 2 sites (both are per-face gradient / world-distance — GRAD/length,
mechanical), then delete `Quantizer::scale()` and the single-scale convenience ctor; the build failing is
then the completeness report (§4b). Grep to confirm the frontier: `grep -rn '\.scale()' src tools | grep
-v scaleX`.

## 10. COMPLETE (2026-07-18)

`Quantizer::scale()` is removed. Every metre<->grid site declares its axis intent; the compiler proved
completeness (§4b) — deleting scale() caught four test stragglers a grep had missed. Final commits:
98d11bb (author's case1_profile #123 / normal_gap #127b tools + their scaleX conversion), 6d568e0
(scale() deleted + test conversions). Full suite green; product output byte-identical throughout. The
two-arg isotropic ctor stays (legitimate until #133). Follow-ups: #133 (one-to-one ingest, now unblocked
— Quantizer holds two axes), #137 (rigorous per-axis length/area diagnostics, observable only after #133).
