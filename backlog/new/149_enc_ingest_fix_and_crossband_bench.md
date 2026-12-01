# 149 — Fix `enc_to_chart.py` on non-polygon DEPARE/LNDARE and add cross-band (Band 3/4 → Band 5) ENC benchmark

**Status:** new  
**Area:** ingest / validation (`tools/enc_to_chart.py`, `src/validate/`, `tools/`)  
**Context:** First real-world ENC test outside NOAA (Japan & Greece Usage Band 3/4 cells paired with Usage Band 5 harbour charts underneath, `data/enc/crossband/`).

---

## Problem

1. **Ingest crash on Greek Band 5 cells:** running `tools/enc_to_chart.py` on `GR5QQK01.000`, `GR5V6K02.000`, and `GR5V6K03.000` fails with:
   ```
   AttributeError: 'LineString' object has no attribute 'exterior'
   ```
   In S-57, `DEPARE` and `LNDARE` layers can contain `LineString` / `Point` / `GeometryCollection` features alongside `Polygon` / `MultiPolygon`. The ingest script assumes `.exterior` unconditionally.

2. **Missing cross-band validation harness (Band 3/4 input → Band 5 truth):**
   Hold-out of a single contour inside one cell is useful, but real cartographic ground truth already exists: Usage Band 3/4 coastal/approach cells paired with Usage Band 5 harbour cells covering the same water (e.g. `JP34NC8G` → `JP54NC8H`/`JP54NC8J`, `JP44MONC` → `JP54MONC`/`JP54MOND`, `GR4APP12` → `GR5V6K02`/`GR5V6K03`, `GR3CFQQK` → `GR5QQK01`/`GR5QQK08`). We need a reproducible benchmark tool that:
   - runs `Naive P1` vs `Strip (#146+#147)` on the coarse Band 3/4 `.chart`,
   - evaluates the resulting surface against the overlapping Band 5 `.chart` **soundings (`SOUNDG`, depth RMSE / mean-abs / p95)** and **intermediate Band 5 isobaths** (e.g. `30 m` in `GR5QQK08` between `20 m` and `50 m` in `GR3CFQQK`) in world metres,
   - prints a clean per-pair table and optionally exports a `/view` scene for visual inspection.

---

## Scope

1. Fix `tools/enc_to_chart.py` so non-polygon geometries in `DEPARE`/`LNDARE`/`DRGARE` are handled cleanly (skip or extract boundary safely without crashing), while preserving exact 1:1 `collapsed=0` ingest.
   - Verify all 12 JP/GR cells in `data/enc/crossband/` convert with `collapsed=0`.
2. Add a cross-band benchmark script/tool (e.g. `tools/crossband_bench` or `strip_lab --truth-chart <band5.chart>`) that aligns Band 3/4 and Band 5 by their geographic `originX/originY` + `scaleX/scaleY` (or shared lat/lon) and reports:
   - Band 5 `SOUNDG` depth error (`mean`, `p95`, `max`, `n`) for Naive P1 vs Strip (`#146+#147`), split into bracketed vs unbracketed.
   - Band 5 intermediate isobath horizontal error (`mean_m`, `p95_m`, `max_m`) where Band 5 has a level absent from Band 3/4.
3. Add a unit/regression test covering non-polygon `DEPARE`/`LNDARE` handling (synthetic fixture or minimal test).

---

## Acceptance

- All 12 cells (`GR3CFQQK`, `GR4APP12`, `GR5QQK01`, `GR5QQK08`, `GR5V6K02`, `GR5V6K03`, `JP34NC8G`, `JP44MONC`, `JP54MONC`, `JP54MOND`, `JP54NC8H`, `JP54NC8J`) convert via `tools/enc_to_chart.py` with `collapsed=0`.
- Cross-band benchmark produces a deterministic Naive vs Strip comparison table on the JP + GR pairs.
- Existing `ctest` (390+ tests) and `scripts/lint.sh` stay green.
