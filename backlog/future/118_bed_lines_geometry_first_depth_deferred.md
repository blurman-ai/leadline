# 118 — Case-2 bed-lines: channel centerline + thalweg on flats; geometry first, depth deferred; per-point check sounding

> **Parked 2026-12-18: bed-line placement is a candidate placement law of #228 for channels; revisit from there.**

- Stage: 4 (case-2 — the thalweg/channel stage of the regime contract)
- Module: GEOMORPH
- Complexity: hard (split into small commits; each has its own check sounding)
- Depends on: 083(A) skeleton (committed a3e4333), 108 persistentNetwork (uncommitted, working),
  029 carve machinery (completed), 085 debug probe, 092 (running separately — case-1; do not couple)
- Blocks: the measured case-2 prize — 1.9 m mean / 5.1 m max missing depth in channel flats
  (`upscale_lab --spots` FLATS table, #117)
- Author steer 2026-07-06 (BINDING; supersedes older per-task wording where they differ)

## The steer (two cases, one contract)

Both cases need a **bed-line** (линия русла) laid as GEOMETRY FIRST; depth is assigned in a
LATER pass from the real depths around the line — never fixed at trace/insertion time.

**Case A — CHANNEL with known boundaries.** The signature: boundaries are KNOWN and typically
straight and near-parallel (chart DRGARE/DEPARE-derived walls, or the analytic channel walls).
The bed between such boundaries is typically LEVELED along the axis:
- dredged/maintained areas: chart-native — DRVAL semantics (DECISIONS DEPARE-reconstruction
  entry; IHO S-57 App. B.1 UOC §5.4). The maintained depth IS the leveled bed, no lit needed.
- natural channels: **no extra literature needed (author, 2026-07-06)** — the leveled bed is a
  COROLLARY of the already-cited thalweg machinery: the MAT constant-slope prior (Thibault-Gold,
  083 step B) gives depth = level ± r·s, and between near-parallel same-level boundaries r is
  ~constant along the axis → depth ~constant = leveled bed. Soundings still override (deep-bias).
  STOP only remains for forcing MORE flatness than the prior + soundings warrant.
Centerline of a near-parallel corridor = medial axis of the boundary pair — the 083 skeleton
machinery already computes this; for straight parallel boundaries the axis IS the straight
midline (degenerate, easy invariant test).

**Case B — THALWEG on flats (no boundaries).** Line comes from the 083 skeleton /
108 persistentNetwork. Candidate insertion sites: midpoints of the TIN edges the line crosses
(bridge edges across the corridor) — insertion points live strictly inside faces or on edges,
originals immutable. **No jaggedness: real seabeds have no broken lines** (#117 wrinkle canon).

## Anti-jaggedness — at TRACE time, not post-hoc (lit digest, verify before use)

`docs/refs/THALWEG_CHANNEL_ALGO_DIGEST.md` (REFERENCE ONLY — re-check anchors in the PDFs):
- none of the five downloaded papers smooths a finished polyline; pick ONE published
  prevention mechanism and adapt TIN-natively:
  1. **LTD rule** (Orlandini et al. 2003 eqs 1-4): signed running sum of perpendicular
     offsets from the ideal ray; each step picks the branch minimizing |accumulated
     deviation|. Junction merge: area-weighted average (Orlandini-Moretti 2009 eq.9).
  2. **Global geodesic** (Passalacqua et al. 2010 eqs 10-12): line = global min of an
     integral cost between two fixed endpoints; eikonal solvers exist for triangulated
     surfaces (Kimmel 2003, cited there).
  3. **Topological cleanliness + pruning** (Moretti-Orlandini 2023; Thommeret 2010):
     forced trees, elevation-ordered FIFO processing, drop segments below a length floor.
- A hand-rolled smoothing constant without a citation = STOP (AGENTS.md §1).
- Constructed axis points snap-round <=1 cell (v2-relax), containment re-checked with
  exact orient2d. No epsilon fixes.

## Depth pass (Phase Z — separate commits, after geometry lands)

Order of authority per point (all three already recorded in DECISIONS/083/029 — this only
fixes the PHASE: applied to the laid line, not at trace time):
1. constant-slope MAT prior: depth = contour level ± r·s (Thibault-Gold; 083 step B) — in
   chart bracket;
2. deep-bias sounding anchor: deepest visible sounding in corridor overrides position AND
   depth, may exit bracket — measured data (083 step C);
3. ANUDEM monotone descent along the line (Hutchinson 1989 — his stream lines carry no
   elevations either; 029 carve), originals zero-tolerance.
Case A leveled bed: maintained depth (dredged) or author-approved rule (natural — STOP above).

## Check sounding (per POINT — the author's requirement; rule: task-needs-check-sounding)

Every inserted bed-line point must be individually accountable in a tool-printed table
(extend `thalweg_render` / the carve gate — base code, not scratch):
`point id | line/arc id | phase-G rule (midpoint/LTD/geodesic/axis) | inside-corridor
(exact orient2d) | offset from axis | phase-Z rule (prior/anchor/carve) | z | bracket
[lo,hi] ok? | monotone-along-line ok? | dist to nearest original node`
Plus per run: wrinkle gauge (freeDihedral mean + badFolds + measuredEdges) before/after —
must not get worse; determinism (re-run byte-identical); `upscale_lab --spots` FLATS rows
before/after = the prize counter. /view layer via the #085 probe (own layer + stage tag) —
the author's gate is the 3D viewer.
Regression rule: existing check soundings (upscale_lab tables, 108 census, carve tests)
unchanged unless explicitly re-based with the author.

## Do NOT

No raster. No depth at trace time. No post-hoc smoothing without citation. No coupling to
092/case-1 (slopes) — this task is flats/channels only; case-1 insertion rules stay as they
are. No constraining edges beyond chart features + carved break-edges already sanctioned by
029 (memory: constraints-are-chart-features-only + 029's carved-thalweg exception). Originals
immutable. STOP points: natural-channel leveled bed; any uncited smoothing constant; branch
selection at ambiguity loci (092 step-4 ballot — author's call).
