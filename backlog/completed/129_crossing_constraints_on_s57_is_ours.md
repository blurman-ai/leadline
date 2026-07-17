# 129 — "Crossing constraints" on S-57 cannot come from the chart — find who makes them

**Status:** completed · **Author steer:** 2026-07-17 ("не может на s57 ничего пересекаться. поставь
задачу поисследовать это") · **Start/End:** 2026-07-17

## 1. Verdict

**The author's premise was exactly right, and it was the whole key.** On the raw S-57 nothing crosses.
Every crossing the CDT ever saw on real ENC input was **manufactured by our own ingest** — by `round()`
onto a decimetre grid in `tools/enc_to_chart.py`. The message that read like a v1 limitation was a bug
report against ourselves, filed months ago and never opened.

**Cause (suspect 2, quantization) — confirmed at its source, not inferred.** In US409860 the 0 m DEPCNT
polyline and the COALNE coastline **share their terminal vertex exactly** (identical lon/lat): they touch,
they do not cross. The DEPCNT vertex sitting 0.26 dm (2.6 cm) *above* the coastline rounds *down* to the
decimetre grid and lands 0.18 dm *below* it. The orientation sign flips; the crossing is born. Verified in
exact rational arithmetic against the raw `.000`.

Our grid was **coarser than the source's own quantum** (S-57 COMF ≈ 1e-7° ≈ 1.1 cm vs our 10 cm). CLAUDE.md
§3 intends the S-57 grid to *be* the grid; we re-quantized on top of it at 10× its step and destroyed the
topology guarantee the source had already paid for.

## 2. Fix

`tools/enc_to_chart.py`: `SCALE = 10` → `SCALE = 100` (centimetre). **A ceiling argument, not a tuned
epsilon**: make the grid as fine as possible so the rounding perturbation stays far under the ENC's real
clearances; the ceiling is `kGridMax = 2^29` (`src/grid.h`), which keeps `inCircle` exact in `__int128`.
The widest cell (US3HA04M, ~655 km) reaches 6.5e7 at cm (margin ×8.2) and would **overflow at mm**. So cm
is the finest *uniform* grid that keeps predicates exact. See DECISIONS 2026-07-17.

**Guardrails held.** Guard not relaxed; nothing epsilon-nudged; no constraint dropped; snap-rounding
(v2-relax) not reached for; originals still exact (`chart_audit` → `origBad=0`). This changes only how the
ENC is *read into* a chart — no pipeline stage moves a chart vertex.

## 3. Промер — `tools/crossing_audit` (new, keepable)

Ingest-only (no mesh, no pipeline), so it sweeps the whole corpus in ~30 s where full `chart_audit` needed
2 min/chart — that cheapness is what made the population number affordable at all.

```
./build/debug/crossing_audit data/enc/US409860.chart        # detail: pairs + provenance matrix
./build/debug/crossing_audit --brief data/enc/*.chart       # population: one line per chart
```

Reports every properly-crossing pair among the constraint set the CDT is fed (DEPCNT segments + COALNE
walls), with **provenance** (`DEPCNT@<level>` / `WALL`), grid coords, and the crossing point in world
coords.

**Numbers, in the order they discriminated:**

| Промер | Result | What it killed |
|---|---|---|
| US409860, pairs | **1**, `DEPCNT@0 × WALL`, endpoints 1 cell apart | one pair ⇒ not systematic ⇒ suspect 1 (double ingest) out |
| Population, dm grid | **5 / 577** cells, one pair each | 4× `DEPCNT@0 × WALL`, 1× `DEPCNT@91.4` self-crossing (hairpin) |
| Raw S-57, exact rational | crossing **absent** pre-round, **present** post-round | suspect 5 (defective ENC) out; quantization confirmed |
| Population, cm grid | **0 / 602** | fix works corpus-wide |

**Suspect 1 refuted directly too:** `cdtInputFromChart` uses DEPARE-derived contours *only* when DEPCNT is
absent (`cdt_input.cpp:94`); US409860 carries 9 DEPCNT levels, so DEPARE never entered the constraint set.

**Discriminator worth reusing:** *a genuine crossing survives grid refinement; a quantization artifact
dies.* All five died — that covers all five without raw-probing each one.

## 4. Diagnostic added to base code

`delaunayConstrained` threw a bare string — which is precisely why this sat unexamined. `crossesLocked`
(bool) → `firstLockedCrossing` (returns *which* edge); `locked` is now a map carrying the wall flag as
provenance. The rejection now names both segments (provenance + vertex ids + grid coords) and says
outright that the geometry was manufactured upstream, pointing at `crossing_audit`. World coords stay in
the tool — `cdt` has no Quantizer and should not grow one.

`segProperlyCross` moved from `cdt.cpp`'s anonymous namespace into `predicates.h`/`.cpp` — it is an exact
orient2d-based predicate, and the audit tool needed the *same* copy, not a twin.

## 5. Acceptance — met

- ✅ Cause fixed at its source (ingest grid), not at the guard.
- ✅ US409860 builds a mesh; `case1_cv` runs: `ALL n=604 | naive 8.13 geo 8.25 hss 13.03 case1 12.20`.
- ✅ Trip-wire still fires on genuinely crossing synthetic input — `cdt_test.cpp::constrained_rejects_crossing_constraints` passes; full suite green.
- ✅ Population: 0 crossings / 602 cells.
- ✅ `chart_audit` on US409860: `degen=0 nan=0 origBad=0`.

## 6. Honest residue

- **cm buys margin, it does not prove safety.** Perturbation drops ≤5 cm → ≤0.5 cm. A cell with sub-cm
  clearance could still flip. Hence: guard stays up, `crossing_audit` stays as the permanent corpus
  instrument. Re-run it after any fresh ENC batch — expect 0.
- **CORRECTED (measured after the fact, 2026-07-17).** This section originally claimed "every real-chart
  number shifts". That was written by inference and is **false**. Measured: same cell (US4AK2EL) ingested at
  dm and at cm, run through `chart_audit` — vertices, faces, slivers, badFolds, worstFold, walls,
  geomorphology counts, coverage and DEPARE are **all identical**; only `dihWorst` moves, by 0.1°. The
  pipeline is genuinely scale-invariant: the TIN comes from integer coords via exact predicates, geomorph
  thresholds are dimensionless, and depth is already in metres. So the re-ingest is **not** a broad
  re-baselining event. The exception that does matter: cells where the dm grid **collapsed vertices** (31
  at cm, 472 in US409860 at dm) have a genuinely different TIN, so their numbers do change — and US409860
  had no numbers at all before, since it did not build.
- 3 of the 5 (US3LA1CB, US3WA46M, US4AK1GO) were not individually raw-probed; they share the signature of
  the two that were, and all died under refinement.

## 7. Corroboration we already had and hadn't connected

JOURNEY **§35** (2026-06-22) found the dm grid inflating the fold counter 15× vs the mm grid — *"a coarse
grid INFLATES the counter"*, lesson: *"fix the ruler first, then the surface."* The ruler was flagged as
too coarse a month before this task, by a completely unrelated промер, and nobody connected it to a chart
that would not build. Two independent symptoms, one cause.

## 8. Lesson

The failure was **silent-by-selection**: cells that threw got quietly dropped from batches, so the measured
population was "charts our ingest doesn't break" and the sample looked healthy ([[worst-case-not-average]]).
A guard that only says *"unsupported"* invites being read as a property of the world; make it **name what it
caught** or it will be mistaken for a limitation and left alone. And when the author says "that cannot
happen in the data" — that is a measurement to run, not an opinion to weigh
([[suspect-own-implementation-first]]).

## 9. Changed files

- `tools/enc_to_chart.py` — SCALE 10 → 100 + the ceiling rationale.
- `tools/crossing_audit.cpp` (new) + `CMakeLists.txt` — the промер.
- `src/cdt.cpp` — `firstLockedCrossing` + speaking rejection; `locked` carries provenance.
- `src/predicates.{h,cpp}` — `segProperlyCross` exposed (moved out of `cdt.cpp` anon namespace).
- `DECISIONS.md`, `docs/JOURNEY.md`, `docs/DATA_SOURCES.md`.
- `data/enc/*.chart` — all 602 re-ingested (gitignored).

## 10. Relation

- **#127** — quoted its estimator baseline from other charts because US409860 had no mesh; US409860 is now
  available, and #127's numbers predate the re-ingest.
- **#070/#071** — real-chart ingest; this is the concrete failing case they were written for.
- **BRIEF §8.1/§8.2** — overlay/snap-rounding stay deferred; this did not become their back door.
