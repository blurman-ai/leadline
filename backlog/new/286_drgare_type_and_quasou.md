# 286 — Preserve DEPARE vs DRGARE type and QUASOU in `.chart`

- Stage: 1 / 2
- Module: INGEST / CDT
- Complexity: small
- Filed: 2026-12-26 (review of #263)
- Relates: #262, #263, #264

`tools/enc_to_chart.py` merges S-57 `DEPARE` and `DRGARE` into a single `DEPARE` block in `.chart`, dropping the object type and `QUASOU`. As a result, `cdtInputFromChart` (#263) uses `DRVAL1` of a dredged area as the foot depth of an adjacent bare shore edge even when the dredged area is marked "not regularly maintained".

Example found during #263 review on `US5HPWCM`: 646 m of bare shore touch dredged areas — 20 edges at maintained depth `3.4 m` and one 108 m edge of MARAD Channel with `DRVAL1 = 3.0 m` and `QUASOU = not regularly maintained`.

**Done when** `.chart` keeps the source object type (`DEPARE` vs `DRGARE`) and `QUASOU`, and #263 does not take a shore foot depth from a dredged area that is not regularly maintained.
