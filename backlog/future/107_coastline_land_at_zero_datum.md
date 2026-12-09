# 107 — Coastline/quay at zero datum: WALL breaks to 0 (+ quay height)

**Status:** parked. Step 1 — done (code+test, **committed `f6310bc`**). Step 2 — superseded in progress by typed-wall work; re-evaluate with #054/#192 before revival.
Author: conversation 2026-06-26.

---

## Findings (from 054 check on real ENC)

1. **"Walls" in `data/enc` — are COASTLINE, not quays.** Maps made by `enc_to_chart.py`, where
   `WALL` = **COALNE** (coastline), `LAND` = LNDARE (land polygons). SLCONS quays
   (CATSLC 4/5/6) — in DIFFERENT ingester (`ingest_s57.py`), not run for these maps.
   So step 1 fixes coastline; real quays with height — step 2.

2. **054 break almost didn't occur.** `wallSideDepths`/`resolveNode` (`wall_zdouble.cpp`)
   required non-wall neighbor on BOTH geometric sides of wall line. At shore-at-land, chart
   nodes exist only on water side → `s.neg<0` → `resolved=false` → fallback to single-z
   (= naive) → **no vertical cliff**. Measurement BEFORE (diagnostic `WALLS` in `chart_audit`):

   | map | wall-nodes | resolved | z-breaks | worstJump |
   |---|---|---|---|---|
   | US4AK3KP | 6461 | 61 | 10 | 36.5 m |
   | US4AK2BF | 183 | 0 | 0 | 0 |
   | US4AK3KS | 1290 | 0 | 0 | 0 |

   Broke only where data on BOTH sides (pier-in-water). "Passed on fixture (water on
   both sides) ≠ works on data".

3. **Dead end: "ingest LAND as z=0" in `cdt_input` — CANNOT do directly.** LNDARE boundary
   coincides with COALNE wall point-for-point. Adding same edge as `wall=false` AFTER
   wall → `applyFlags` overwrote wall-flag to false → `wall-nodes=0` + DEPARE violations.
   Lesson: coinciding geometry cannot be duplicated with different constraint type. Rolled back.

---

## Step 1 — coastline → 0 (DONE, committed `f6310bc`)

Solution at mechanism level, no new geometry: empty (dry) wall side = land →
datum `kCoastlineDatum = 0`. One neighbor enough; empty side set to 0.

- `src/geomorph/wall_zdouble.cpp`: `resolveNode` + `buildWallField` — `u>=0 && (pos||neg)`,
  empty side = `kCoastlineDatum`.
- Diagnostics `WALLS` (keepable): `src/validate/surface_diag.{h,cpp}` (fields `wallFaultFolds`,
  `worstWallJump`), `tools/chart_audit.cpp` (print resolved/maxContrast/breaks/worstJump).
- Test: `tests/wall_zdouble_test.cpp::wall_zdouble_coastline_drops_to_zero_datum`
  (one-sided chart: data only west → 20/21 nodes → 0, cliff 14 m). 295 tests green.

**Measurement AFTER:** KP resolved 61→4248 (breaks 10→908), BF 0→77 (63 breaks, 20 m),
456612 0→76 (6 m). originals-exact intact; DEPARE +2/5044 on KP (worst unchanged — existing
nested-DEPARE, not ours).

**Gate (author):** `/view data/enc/US4AK2BF.chart` — visible cliff water→0. Data
dumped to `data/gate107/`.

---

## Step 2 — quay height (OPEN)

Goal: quay (SLCONS) gives dry side not at 0, but at **height of top of quay above zero**
(default **3 m**). Sign: depth positive downward → `back = -quayHeight` (= -3.0).
Coastline (COALNE) remains at 0.

**Problem:** now `.chart` format does NOT distinguish coastline from quay — both = `WALL`
(from different ingesters). Heuristic "empty side = land" gives only 0; for exact
quay-3m, must know WALL TYPE. Plus pier-in-water (CATSLC 4) has data on BOTH sides —
no "empty side", can't apply height this way, needs explicit tag.

### Tagging variants (choose)

- **A. Wall type enum in format.** `WALL` block gets type: `coastline` (back=0) /
  `quay` (back=-quayHeight). Ingesters set: COALNE→coastline, SLCONS→quay.
  No tag (old maps) — default coastline. Parameter `quayHeightAboveDatum` (default 3).
  *Plus:* semantic, extensible. *Minus:* touches format + both ingesters + reader/writer.

- **B. Explicit `backZ` on each WALL block.** Ingester writes dry-side datum in block
  (coastline→0, quay→-3). Mechanism just reads. *Plus:* mechanism dumb, all semantics in ingest; flexible (different heights per quay from HEIGHT/VERLEN S-57 if available).
  *Minus:* format changes anyway; "magic number" moves to data.

- **C. No format, global config.** One `wallBackZ` per run (default 0).
  *Plus:* minimum code. *Minus:* NOT distinguish coastline and quay — cannot "coast 0, quay 3"
  on one map. Effectively only changes global datum.

- **D. Defer: quays only via `ingest_s57`.** Don't touch enc_to_chart maps; run
  SLCONS ingest separately, tag its walls as quay (variant A/B, apply
  only on real quay data). *Plus:* step 1 covers 95% (coastline), quays — when real SLCONS-data appears. *Minus:* two sources, quays invisible
  on current maps.

**Recommendation:** B (backZ per block) cleanest by separation of concerns —
ingest knows S-57 semantics and height, mechanism just applies. A — if want explicit
human-readable type in format. C — only as quick experiment.

### What else to decide in step 2
- Quay side: which side is "dry/top"? At coastline — empty side. At pier-in-water both
  sides have data — need rule (e.g., side inside LAND polygon, or explicit tag).
- Take height from S-57 `HEIGHT`/`VERLEN` SLCONS when available, and 3 m — just default?

---

## Open questions / tails (not blockers of step 1)

- **US4AK3KS barely breaks** (1 break at resolved=43): shore there on convex
  hull boundary, no dry FACES → no ground to drop to. Not bug. Future question: need
  land surface at all (triangulate LAND interior so shore reads everywhere)?
- **DEPARE +2 on KP** (5044 samples, worst unchanged): probably sample at shore hit
  nested-DEPARE area. Check if cleaning DEPARE invariant.

## Links
- 054 vertical fault (`src/geomorph/wall_zdouble.*`).
- 012 ingest SLCONS/COALNE/LNDARE; ingesters `tools/ingest_s57.py`, `tools/enc_to_chart.py`.
- `DECISIONS.md` — clean-room: S-57 semantics COALNE/LNDARE/SLCONS from public catalog.
- JOURNEY `#107`.

## Backlog hygiene disposition (2026-12-09)

Parked in `future/` under the agent-applied #168 triage delegated in DECISIONS 2026-12-09. Step 1 (coastline at the zero datum) is done. The remaining quay/wall representation is tied to the wall-model work represented by #054/#192 and must be re-evaluated before revival.
