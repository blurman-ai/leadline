# 065 — SPIKE: CT-surface gives free-edge folds on some real tiles

> **Closed 2026-12-18 as merged into #229 (C1 Clough–Tocher path): the free-edge folds of the existing CT surface are that ticket's first check.**

- Type: **SPIKE** (understand mechanism — CT claimed C1, folds on free edges should NOT exist)
- Stage: 4 (surface)
- Opened: night audit 100 EMODnet tiles (2026-06-22, JOURNEY 31)
- Related: 055 (continuity/creases), 057 (self-test folds), 058 (Powell-Sabin C1), DECISIONS (CT-recipe)

## Fact

`audit_grid` → `surfaceDiagnostics`: on **14 of 100** real tiles `geomorphBadFolds > 0` — geomorph-surface
jump on FREE (not constrained/wall) edge, worst to **8.88 m**, dihedral angle on
free edge to **155.9°**. On most tiles 0 (CT holds C1), but not all.

## Fork (why SPIKE)

Reduced Clough-Tocher (Kosinka & Cashman 2015) — C1 by construction; free-edge folds should NOT exist.
So either: (1) in some configurations our CT-recipe/gradients (LSQ + tension, 055) break C1; (2)
tension-pass (gradient reduction on ringing faces) breaks C1-agreement of derivatives across edge; (3)
foldEps=0.05 catches numerical noise at degenerate/thin faces (slivers ~5–11%). What exactly — must
localize before "fixing".

## VERIFIED (2026-06-22): tension NOT to blame

Experiment (disable `tensionGradients`, measure badFolds on problem tile): tension OFF gave
MORE folds, not fewer (5→8, worstFold 0.90→1.05). So hypothesis "tension breaks C1" REFUTED —
folds from CT-recipe itself / thin faces (slivers ~5–11%), not from tension. Redirect spike:
check near-sliver faces and CT micro-joints, not tension.

## What to do in spike

- Take specific tile with folds (from `data/audit_report.txt`), find EDGE with maximum jump,
  look: is this near-sliver? adjacent tension-dampened face? micro-triangle CT joint?
- Test tension↔C1 hypothesis: disable `tensionGradients` and recompute badFolds (if drop to 0 —
  tension guilty, need C1-preserving ringing suppression).
- Check against 057 (self-test already measures these folds on analytics) — there 0 on free? If yes, real
  data uncovered configuration absent in fixture.

## NOT to do

Don't raise foldEps so "folds disappear" — that's masking. First localize mechanism.

## Data

`data/audit_report.txt` (fields badFolds/worstFold/dihWorst), `tools/audit_grid.cpp`.

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current but PRIORITY DOWN — CT is not the production method (AnisoParams default is
MlsC0); folds concern the optional CT path. #117 adds a scope caveat: fold counters only measure
edges with both faces non-sliver (SurfaceDiag.measuredEdges, new) — on sliver-heavy tiles report
the fold RATE per measured edge, not raw counts, before concluding anything.
CHECK SOUNDING: surfaceDiagnostics (now with measuredEdges) on the 14 problem tiles, rate-based.
