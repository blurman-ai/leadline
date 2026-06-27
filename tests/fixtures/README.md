# Test fixtures

Small (KB) deterministic data **committed** for tests. Bulk data and large
real runs not here — they in `data/` (gitignored). Policy and sources —
[docs/DATA_SOURCES.md](../../docs/DATA_SOURCES.md).

Rule (as "fixtures mandatory" in archcheck): feature that cannot be tested with fixtures
is not implemented.

## Structure

```
tests/fixtures/
  synthetic/        hand-crafted mini-inputs (ours, no licenses)
  real/             tiny clips of public data (with LICENSE/attribution)
  golden/           reference outputs (invariants, gates)
```

## Rules

- **Size — kilobytes.** Large real tile → `data/`, not here.
- **Each fixture in `real/`** accompanied by `SOURCE.md`: URL, exact parameters
  (bbox / cell ID / coverage date), download date, sha256, license/attribution.
- **Licenses:** NOAA ENC (S-57) — public domain; EMODnet / GEBCO — free, attribution
  required (attribution text in `SOURCE.md` nearby). Public data only (clean-room).
- **Determinism:** same inputs → same outputs; golden-references updated deliberately, with
  explanation in commit, not "because test went red".

## What will appear as tasks progress

- `004` (predicates): test fixtures are coordinate tuples right in code, not files.
- `011` (EMODnet ingest): tiny GeoTIFF-clip in `real/` + `SOURCE.md`.
- `012` (NOAA ENC S-57): small S-57 cell clip in `real/` + `SOURCE.md`.
- `010`/`013` (gates): golden input data (contours/soundings/DEPARE) in `golden/`.
