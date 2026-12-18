# 064 — SPIKE: mass over-detection of banks/pits on real seabed

> **Closed 2026-12-18 as superseded: the `detectBankLifts` path it audits is no longer a height source (BRIEF §1.1); bank detection is the landform track (#217–#226).**

- Type: **SPIKE** (investigate threshold/criterion — this is fork, not blind fix)
- Stage: 4 (geomorphology, banks)
- Opened: night audit 100 EMODnet tiles (2026-06-22, JOURNEY 31)
- Related: 042 (bank detection), 059 (invalid-flat), 062 (multi-scale membership), 061 (dome shape)

## Fact (on real data)

`detectBankLifts` on 100 unique tiles finds **average ≈298 "banks" per tile** (max 1125). On 9
tiles — ABSURD amplitudes (maxAmp to **546 m**). This is obvious over-detection: real 192×115 tile does not
contain hundreds of banks. Reason: "flat triangle = artifact" (Ware PST) triggers on ANY
near-flat triangle, and on real seabed there are many (gentle slopes, plains), and they are NOT artifacts —
this is real gentle seabed.

## Fork (why SPIKE)

"Flat triangle" as SOLE bank indicator is untenable on real data. Need TIGHTENING
criterion — but which exactly, that's choice:
1. **Closure/partial contour wrapping** (059 A7): bank — where isobath (even partially)
   wraps sounding of different level, not any flat triangle. On analytical seabed not exercised
   (open isobaths, §23/§30) — on REAL tiles closed isobaths exist → check.
2. **Multi-scale membership** (062): bank stable across scales; noise flat triangle — not.
3. **Minimum relief/significance**: TPI-amplitude above noise threshold; area/coverage.
4. **Sounding strictly INSIDE closed loop** (042 A), not just visible (B4 too weak on open seabed).

## What to do in spike

- On real tiles count: how many "banks" survive closed-loop criterion (042 A) vs current
  flat-triangle. Expectation: order of magnitude fewer.
- Compare with actual tile geomorphology (are there real banks in truth-seabed).
- Select criterion (or combination) → enter DECISIONS, then implement in 042.

## NOT to do

Don't set arbitrary amplitude/count threshold to "make it less", without justification. First measure
which criterion actually separates bank from gentle seabed on REAL tiles.

## Data

`data/audit_report.txt`, `tools/audit_grid.cpp`. Tiles `data/real_tiles/` (gitignored).

## Check sounding / triage 2026-07-06 (#117 session; rule: task-needs-check-sounding)

VERDICT: current spike, untouched by #117 (detectBankLifts logic not revisited).
CHECK SOUNDING: audit_grid batch over the same 100 EMODnet tiles (tools/audit_run.sh) BEFORE/AFTER any
criterion change: mean banks/tile, max amplitude, absurd-amp count (target 0). The 2026-06-22
numbers (mean 298/tile, maxAmp 546 m) are the frozen baseline readings.
