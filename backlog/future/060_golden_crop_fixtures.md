# 060 — Golden-crop fixtures from real data

> **Parked 2026-12-18: test-infrastructure idea; the #220 fixtures and frozen sites cover the current checks.**

**Status:** new (catalog of techniques + plan; don't cut data at this step — separate step)

## Why

Analytical seabed (`SeabedParams`) monotone-sloped and produces almost no truly CLOSED
isobaths — so `contour_loop` module (042 A) tested only on hand-made square fixture,
on seabed gives 0 loops (JOURNEY §23). Test `contour_loop_on_seabed` degenerates to checking
determinism (0 == 0), not function. Need fixtures that exercise what code built for:
**small real crop with isolated bank/pit (closed isobath + sounding inside) +
fixed expected result (golden)**.

This fixes common pattern from JOURNEY (§21–23): "passed on convenient fixture" hides coverage gaps;
real crop with expectation catches them in CI, not at author demo.

## Established techniques (for article — not DIY)

- **Golden master / golden file testing** = **characterization tests** (M. Feathers, *Working
  Effectively with Legacy Code*, 2004): real input → reference output in repo, test fails on
  deviation.
- **Approval testing** (L. Falco, ApprovalTests): first run approved by human → reference.
  Matches our visual gate (approved by eye once).
- **Snapshot testing** (Jest) — same technique in JS world.
- **Regression test tiles / reference datasets** — standard in geo industry (GDAL/PROJ/GRASS/PostGIS
  maintain small real tiles with reference outputs).
- Sanctioned by our AGENTS.md: *"tiny public-data crops, golden outputs"* under `tests/fixtures/`.

## Plan (by steps, data — separate step with approval)

1. **Catalog + convention** (this file): where crops live (`tests/fixtures/crops/<name>/`), golden
   format (input + `expected.json`: loop count, covered soundings, target depths), how
   origin documented (entry in `docs/DATA_SOURCES.md`: source, ENC cell, bbox,
   reproducible crop command).
2. **Data selection (SEPARATE step, author approved):** find in public S-57 ENC cell with
   isolated bank/pit (closed `DEPCNT` + `SOUNDG` inside), extract minimal bbox.
   Only public data (clean-room). If loading blocked in environment — task waits.
3. **Golden:** run pipeline on crop, fix output as reference, approve by eye (gate).
4. **Test:** replace degenerate `contour_loop_on_seabed` (or add nearby) with assert against
   golden: loops > 0, sounding inside found, bank binding matched.
5. Next — use golden-crop per-stage (bracket, banks, RMSE-headline).

## Connections

- 042 A (closed contour) — this test finally exercises it.
- 059 (invalid-flat catalog), 057 (surface self-test) — candidates for golden-crops.
- JOURNEY §21–23 — motivation (real data catches what fixture hides).
- AGENTS.md §"Self-check" (rule verify-on-real-data), §"What verified means".
