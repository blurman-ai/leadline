# 104 — SPIKE: applicability of CAD/mesh validation ideas to #100/#103 diagnostics

- Stage: 4 / validate
- Module: VALIDATE / PROBE / GEOMORPH
- Complexity: medium
- Status: **completed** (2026-06-25) — findings recorded; R1 implemented as separate task **#105** (`ad500a9`); R2 deferred
- Opened: 2026-06-25 · Completed: 2026-06-25
- Related: 100 (inspection harness), 103 (agent section probe), 089 (feature facade), 072/077/080 (sliver/needle)
- Spawned: **105** (PROBE TRUST coverage rollup — R1, completed)

## Goal

Record result of external sources analysis on agent/CAD geometry validation and mesh-quality diagnostics:
**almost all useful already in #100/#103**, don't start second diagnostics layer and don't duplicate
existing localization / CSV-first / PNG-gate / sliver-aware edge diagnostics.

This is **analysis spike**, not feature. Findings already recorded below. Code only after separate author decision.

## Context

After analyzing tasks #100/#103, external analogs emerged:

- CADSmith: programmatic geometric validation loop for LLM-generated CAD;
- IterCAD: closed-loop generate → verify → refine, survivor-bias-free evaluation;
- CGAL Polygon Mesh Processing: degenerate / needle / cap / non-manifold as different defect classes;
- Triangle/Shewchuk: high-quality triangulation as separate goal, not equal to “valid topology”.

Part of ideas already in leadline:

- case localization (`face`/`component`, bbox, wall/frame, edge distance);
- numeric-first package (`grid.csv`, `normals.csv`, `edges.csv`, `sections.csv`, `meta.txt`);
- PNG-gate as plotting-only over same data;
- `edgeDihedral` with `n/a(sliver)` instead of fake metric;
- smoke-check separate from shape interpretation.

Spike conclusion: don't duplicate. Remaining useful minimum — only compact trust/coverage rollup for #103
(R1), plus deferred mesh-quality split (R2) only if R1 proves insufficient on real-data gate.

## What to consider already closed

- programmatic measurements — exists (`grid/normals/edges/sections/meta`);
- localization — exists (`face/component`, bbox, wall/frame, edge distance);
- PNG-gate — exists and plotting-only;
- sliver-aware edge diagnostics — exists (`edgeDihedral` → `n/a(sliver)`, `n_sliver`);
- smoke separate from shape — exists;
- agent/author judges shape — already fixed in #100/#103.

## Remainder after spike

- **R1 (✓ DONE → #105, `ad500a9`):** compact `PROBE TRUST` / coverage rollup. Implemented, gate passed
  (`full`/`partial`/`weak` achievable on real run), test `probe_trust` green. Spec for executor recorded
  below (kept as historical record).
- **R2 (defer):** per-patch min-angle / edge-ratio / needle-cap split. Do only if R1 proves insufficient on
  real-data gate.
- Rest — `already exists` or `reject`, see findings below.

## Acceptance / kill-criterion

Spike is closed as analysis: matrix, kill-list, R1 and R2 below. Must not grow into new framework. If author
gives no separate command on R1, make no code changes from #104.

## Public sources

See general reference:

```text
docs/refs/README.md
```

section “Agent geometry validation / CAD-loop references (#100/#103)”.

## Do NOT do

- Don't code within spike.
- Don't re-propose what exists: localization, CSV-first, PNG-gate.
- Don't turn #103 into shape classifier.
- Don't add absolute thresholds “this is bank/channel/trash”.
- Don't vendor Triangle/CGAL; use only as public reference-ideas.

---

# Spike results (findings, 2026-06-25)

## TL;DR

Went through sources, actual code (`section_probe`, `surface_diag`, `geometry_check`, `corridor`,
`label_components`, `tools/inspect_at.cpp`) and searched fresh agent/CAD-loop work. **Conclusion: 90% of
external analog ideas already implemented in leadline** (numeric-first package, localization, PNG-as-plotting,
smoke separate from shape, shape discriminator in numbers = `CorridorProbe`/`ClosureStats`, sliver-counter).
Remains **one real cheap delta** → move to follow-up and detail for Haiku below (**R1**). Second (**R2**)
— deferred, only if R1 insufficient. Everything else: `already exists` or `reject`. **Spike kill-criterion
met: 1 follow-up (+1 deferred), no new framework.**

Main principle findings don't violate: probe measures, agent judges shape. All recommendations — statuses on
**measurement reliability** (is window adequate, all sliver?), **never** on shape.

## Matrix "source → idea → status"

| Source | Idea | Status in leadline |
|---|---|---|
| CADSmith (arXiv:2603.26512) | programmatic geometric measurements + two nested correction-loop; VLM-judge as holistic-eval | **already exists** (numeric-first probe + author/agent-judge). VLM-judge → **reject**: viewer-gate ([[gate-is-3d-viewer]]) closes it, no auto-VLM |
| IterCAD (arXiv:2606.13368) | action → executable sandbox → compile/visual feedback → iteration | **already exists**: build → probe → findings → fix (#100 workflow) |
| CAD-Coder (arXiv:2505.19713) | geometric reward, not just syntax | **already exists**: 089-label = `CLAIMED`, checked against raw facts not "compiled" |
| Self-Improving CAD + FEA (arXiv:2605.17448), COSMO-Agent (2605.20190), Physics-in-the-Loop (2605.19717) | physics simulation (FEA/CAE) as feedback-signal | **reject**: no physics in leadline; truth-loop = held-out bathymetry RMSE (#038/#069), different layer, not probe |
| CGAL Polygon Mesh Processing | degenerate / needle / cap / non-manifold — DIFFERENT defect classes | degenerate+non-manifold → **already exists** (`geometry_check`). needle/cap split → **useful delta** (R2, deferred) |
| Triangle (Shewchuk) | quality triangulation ("no small angles") ≠ valid topology | **partial exists**: `SurfaceDiag.slivers` + `n_sliver` in probe already. Min-angle distribution per patch → **useful delta** (R2) |
| Verdict library (Stimpson 2007) | citable formulas: `min-angle`, `edge-ratio`, `radius-ratio`, `aspect` | **reference** for R2. `scaled-Jacobian`/`condition`/`distortion` → **reject** (overkill for 2D triangle, YAGNI; min-angle+edge-ratio already catch sliver/needle) |
| Sorgente 2023 survey | review of mesh quality indicators | **reference**: confirms "take minimal set" |
| LLM-agent eval (AutoLibra, LLM-as-judge, trajectory metrics) | metric induction from feedback / judge-LLM | **reject**: not geometry; #100 findings already free text of fresh reviewer-agent (P6) |
| Hausdorff / IoGT mesh-fidelity | similarity to ground-truth | **already planned elsewhere**: this is #069 (independent-truth RMSE), not probe business; probe ground-truth-free |

## What #103 is MISSING (answer to brief questions 2–4)

Raw data exists but **scattered** in output: off-mesh nodes visible as `.` in grid, sliver as `n_sliver=33`,
geo-section skip as line `geo=skipped`. **No single honest rollup "can we trust this window at all".** Cheap
agent (especially Haiku) forced to assemble trust from scattered numbers — easily passes project classics
([[verify-on-real-data]], [[worst-case-not-average]]): "numbers out → named shape" though window inadequate
(BANK-1: all edges sliver, smoothness **unmeasurable**, yet label tempts). This is the remaining useful minimum.

## Recommendations (by decreasing value)

### R1 — PROBE TRUST: compact rollup-status of measurement reliability  ✓ IMPLEMENTED → #105 (`ad500a9`)

**What:** one re-summary (`coverage = full | partial | weak`) over already-collected counters +
line `interpretation_status=agent_required`. Printed to stdout-summary and `meta.txt` next to raw data from
which derived (audit-first, [[diagnostics-into-base-code]]).

- **Where:** `tools/inspect_at.cpp` (output) + pure function in `src/validate/section_probe.{h,cpp}`
  (probe-logic already lives there — `probeRegion`/`centralGradient`).
- **Fields** (close brief question 2): `onmesh_nodes/total_nodes`, `measured_edges/total_edges`
  (= total − sliver), `geo_sections_full`, result `coverage_status`, `interpretation_status`.
- **Why not oracle:** judges **window adequacy**, not shape. Refusal to classify shapes coded explicitly
  (`interpretation_status=agent_required`). Thresholds about measurability, not "bank/channel". Clean-room-safe
  (pure integer counters).
- **Cost:** cheap by tokens (1 stdout line + ~7 pairs in meta), code once (≤50 lines + 1 test-case).
  As-built and diagnostics → `backlog/completed/105_probe_trust_coverage_status.md`.

### R2 — per-patch mesh-quality split (needle/cap + min-angle distribution)  ⟵ useful delta, DEFERRED

Only if R1 proves insufficient on real-data gate. Delta is small: `SurfaceDiag` already gives `slivers` and
dihedral angles **globally**; new — needle↔cap split (CGAL) and `min_angle_p05/median`, `edge_ratio_max`
**per patch** (Verdict-formulas). **Don't start within spike** — risk inflating into "mesh-quality framework"
(this is spike failed-criterion). Open as separate micro-task after R1 if needed.

### R3 — independent statuses instead of one merged summary (question 4)

Print orthogonally and next to raw data: `topology_status` (from `geometry_smokeCheck` on patch faces),
`coverage_status` (= R1), `interpretation_status=agent_required`. **R3 not separate task** — form of R1
presentation (see stdout format in spec). `mesh_quality_status` separate line — only with R2.

## #100 vs #103 (question 5)

- R1 — **first in #103** (raw-probe `inspect_at`): there agent decides per point.
- In #100 same rollup useful **per-case** (case on sliver-dominant/off-mesh patch reviewer should
  down-weight). → potentially **common helper** (`probeTrust` in `section_probe`) called by both.
  **But don’t pre-build:** #100 complete; backport to its package — separate ≤1 follow-up, only if real
  #100-case requests. Now write common helper to be clean and reusable, but plug only in #103.

## Kill-list (do NOT do)

- Absolute shape thresholds ("this is bank/channel/trash") — turn probe into oracle (C2/C3-drift).
- `scaled-Jacobian` / `condition number` / `distortion` (Verdict) — overkill for 2D, YAGNI.
- FEA/physics-in-loop (Self-Improving CAD / COSMO / Physics-in-the-Loop) — no physics; truth-loop is #069.
- Auto-VLM-judge (CADSmith outer loop) — viewer-gate already covers it.
- Hausdorff/IoGT — this is #069 (vs ground-truth), not probe.
- Don’t vendor Verdict/CGAL/Triangle — only public formulas.
- Don’t turn R2 into general "mesh-quality framework" (spike failed-criterion).

## New public sources

Added 2 lines to `docs/refs/README.md` → "Agent geometry validation / CAD-loop references (#100/#103)":
**Verdict library (Stimpson 2007)** — citable triangle-quality formulas (needed per CLAUDE.md §1 for R2);
**Sorgente 2023 survey** — minimal metric set choice. Fresh CAD-loop work (Self-Improving CAD 2605.17448,
COSMO 2605.20190, Physics-in-the-Loop 2605.19717) — in kill-list (physics doesn’t fit), didn’t pull into
reference.

---

# R1 — Spec for Haiku (PROBE TRUST block)  ✓ IMPLEMENTED (#105, `ad500a9`)

> **This spec is complete** — see `backlog/completed/105_probe_trust_coverage_status.md` (as-built, gate,
> thresholds, diagnostics). Text below kept as historical record of what was given to Haiku (material for
> article: spike → spec → delegation to executor → verification). Reality differed in one: consumer-half
> (call + print + meta) author wired in parallel in `5b95631`/`3aa5e67`, and Haiku closed producer
> (`probeTrust`) and removed duplicate `buildMeshFromChart` — together this widened HEAD build.
>
> ─── original spec ───
>
> Executor: Claude Haiku. Task is **narrow and mechanical**. Do NOT classify shape, do NOT touch
> classifier/corridor, do NOT add shape thresholds. Only count window reliability counters and print.
> Before coding read `tools/inspect_at.cpp` and `src/validate/section_probe.{h,cpp}` IN FULL. Commit
> only by author command.

## What we do

Probe `inspect_at` already collects: `Grids.valid` (on-mesh nodes 10×10), `EdgeStats` (`nFree/nContour/nWall/nSliver`),
and flag — did geo-sections land (return `writeSections`/`sampleGeoField`). Add **window reliability rollup-status**
and print one line + in `meta.txt`. Nothing new on shape.

## Files (touch exactly these)

1. `src/validate/section_probe.h` — add `enum class ProbeCoverage`, `struct ProbeTrust`, declare `probeTrust(...)`.
2. `src/validate/section_probe.cpp` — implement `probeTrust(...)` (pure, numbers only).
3. `tools/inspect_at.cpp` — count inputs, call, print in summary and record in `meta.txt`.
4. `tests/section_probe_test.cpp` — 1 test-case `probe_trust` (pure function, ready numbers).

New files — 0. New classes — 0 (`ProbeTrust` — passive data carrier, fields no `_`). New abstractions — 0.

## Interface (in `section_probe.h`)

```cpp
// Reliability of measurement WINDOW of probe (#103/#104 R1) — NOT about seabed shape. Says can we trust
// numbers at all: is patch covered by mesh, are dihedral angles measurable (not all sliver),
// are geo-sections landed. Shape still judged by agent (interpretation_status=agent_required).
enum class ProbeCoverage
{
  Full,    // window adequate: almost all on-mesh, geo-sections exist, edges mostly measurable
  Partial, // partial: some off-mesh / some edges sliver — numbers trustworthy with caveat
  Weak     // window inadequate: much off-mesh OR all edges sliver — don't assert shape here
};

struct ProbeTrust
{
  int gridValid = 0;          // on-mesh grid nodes
  int gridTotal = 0;          // total nodes (kGridN*kGridN = 100)
  int measuredEdges = 0;      // edges with real dihedral angle (= totalEdges - sliver)
  int totalEdges = 0;         // total edges in patch
  bool geoSectionsFull = false;
  ProbeCoverage coverage = ProbeCoverage::Weak;
};

// Pure, deterministic: numbers only. Thresholds — window MEASURABILITY, not shape.
[[nodiscard]] ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges,
                                    bool geoSectionsFull);
```

## Implementation (in `section_probe.cpp`)

Thresholds — `constexpr`, annotate "measurement adequacy, NOT shape". Logic exactly:

```cpp
ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges, bool geoSectionsFull)
{
  constexpr double kOnMeshWeak = 0.60; // < 60% on-mesh nodes → can't trust window
  constexpr double kOnMeshFull = 0.95; // >= 95% on-mesh → coverage full
  constexpr double kMeasuredFull = 0.50; // >= 50% edges measurable (not sliver) → smoothness measurable
  ProbeTrust t{gridValid, gridTotal, measuredEdges, totalEdges, geoSectionsFull, ProbeCoverage::Partial};
  const double onMesh = gridTotal > 0 ? static_cast<double>(gridValid) / gridTotal : 0.0;
  const double measured = totalEdges > 0 ? static_cast<double>(measuredEdges) / totalEdges : 1.0;
  if (onMesh < kOnMeshWeak || (totalEdges > 0 && measuredEdges == 0))
  {
    t.coverage = ProbeCoverage::Weak; // low coverage OR all edges sliver → nothing to measure
  }
  else if (onMesh >= kOnMeshFull && geoSectionsFull && measured >= kMeasuredFull)
  {
    t.coverage = ProbeCoverage::Full;
  }
  return t; // else Partial (default)
}
```

## Wiring (in `tools/inspect_at.cpp`)

`geoSec` known only after `writeSections`. So count and print trust **in `writeArtifacts`**, right after
line `sections:` (that's where `geoSec` arrives). Fair: trust depends on whether geo-sections landed.

1. In `writeArtifacts(...)`, after `const int geoSec = writeSections(...)`:
   ```cpp
   int gridValid = 0;
   for (char v : pr.g.valid) { gridValid += (v != 0); }
   const int totalEdges = static_cast<int>(pr.edges.size());
   const ProbeTrust trust = probeTrust(gridValid, kGridN * kGridN, totalEdges - pr.r.es.nSliver, totalEdges, geoSec != 0);
   ```
2. Status name — tiny helper next to `corridorName`:
   ```cpp
   const char *coverageName(ProbeCoverage c)
   {
     switch (c) { case ProbeCoverage::Full: return "full"; case ProbeCoverage::Weak: return "weak";
                  default: return "partial"; }
   }
   ```
3. Print (one line, next to raw data):
   ```cpp
   std::printf("trust: coverage=%s (on-mesh %d/%d, geo-sections=%s, edges-measured %d/%d)  interpretation_status=agent_required\n",
               coverageName(trust.coverage), trust.gridValid, trust.gridTotal, trust.geoSectionsFull ? "full" : "skipped",
               trust.measuredEdges, trust.totalEdges);
   ```
4. In `writeMeta(...)` (or in `writeArtifacts`, appending to `meta.txt`) add pairs:
   ```text
   coverage_status,<full|partial|weak>
   onmesh_nodes,<gridValid>
   total_nodes,100
   measured_edges,<measuredEdges>
   total_edges,<totalEdges>
   geo_sections_full,<0|1>
   interpretation_status,agent_required
   ```
   Easiest: pass `trust` to `writeMeta` (extend signature) OR append block in `writeArtifacts` after
   `writeMeta(dir, r)` with same `fopen(..., "a")`. Pick first (one writer = one source of truth).

> Print order: line `trust:` from `writeArtifacts` (after `sections:`), depends on `geoSec`.
> `printSummary` do NOT touch — no `geoSec` there.

## Test-invariant (in `tests/section_probe_test.cpp`)

Pure function → feed ready numbers, check enum. One `LL_TEST(probe_trust)`:

```cpp
LL_TEST(probe_trust)
{
  // full window: all on-mesh, sections exist, edges measurable
  LL_CHECK(probeTrust(100, 100, 40, 51, true).coverage == ProbeCoverage::Full);
  // weak: < 60% on-mesh nodes
  LL_CHECK(probeTrust(50, 100, 40, 51, true).coverage == ProbeCoverage::Weak);
  // weak: all edges sliver (measured == 0), even if nodes on-mesh (BANK-1 case)
  LL_CHECK(probeTrust(100, 100, 0, 51, true).coverage == ProbeCoverage::Weak);
  // partial: some off-mesh / some edges sliver
  LL_CHECK(probeTrust(80, 100, 18, 51, true).coverage == ProbeCoverage::Partial);
  // partial: nodes exist but geo-sections didn't land → not Full
  LL_CHECK(probeTrust(100, 100, 40, 51, false).coverage == ProbeCoverage::Partial);
}
```

(Exact macro names check in `tests/test_harness.h` — `LL_TEST`/`LL_CHECK` by repo canon.)

## Gate / self-check (before saying "done")

1. Build Debug, `ctest -R section_probe` green.
2. Run `inspect_at` on 2–3 points from #103-run and **eyeball** line `trust:` against raw data:
   - channel (566,500): many valid nodes, measurable free-edges exist → expect `partial`/`full`;
   - BANK-1 (all edges sliver): expect `weak` (that's the task point — window unmeasurable);
   - point near mesh edge (some off-mesh nodes) → `partial`/`weak`.
   If line contradicts grid/counters — **bug, fix before done** ([[verify-on-real-data]]).
3. Skeptic-pass: confirm `coverage=weak` really means "can't claim shape here", not just "few edges".
   If doubt remains — say so, don't write "done".

## Commit budget / bounds

- ≤50 new lines (no test), 0 new files, 0 new classes (`ProbeTrust` — data carrier), 0 new abstractions.
- Determinism: numbers only → byte-for-byte reproducible.
- Do NOT change: `corridor.*`, `feature_label.*`, classifier 089, geomorph-path. Only probe + its test.
- Style: LLVM+Allman, 120 cols, data-carrier fields no `_`. `clang-format`/`cppcheck`/`lizard` green.

## DoD R1

- [ ] `probeTrust(...)` — pure, in `section_probe.{h,cpp}`; `probe_trust`-test green.
- [ ] `inspect_at` prints line `trust: coverage=…` and writes 7 fields in `meta.txt`.
- [ ] Run on real/synthetic point: `weak` on sliver-dominated window, `full`/`partial` on healthy — eyeballed.
- [ ] Lint/format/lizard green; commit ≤50 lines; probe does NOT judge shape.
