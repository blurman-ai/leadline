# 196 — Typed corpus is stale after #194: AU439145 aborts, 3 of 17 corpus pairs unmeasured

- Stage: 4 (corpus inputs)
- Module: INGEST / VALIDATE
- Complexity: quick_win — no code change, 24 conversions, `crossing_audit`, 68 bench runs (17 pairs × 4 lanes); the
  real cost was recreating the conversion environment (pyogrio)
- Depends on: — (#194's filter is on `master`: `a201127`, `19acda2`)
- Blocks: every 17-pair corpus claim — the #170 re-decision, #195, and the corpus tables of
  `backlog/glm/hinge_study/REPORT.md`
- Wave: corrective
- Touches: `data-local/` only (gitignored, regenerable); `backlog/glm/hinge_study/REPORT.md` for the corpus tables
  (Scope item 7)
- Executor: agent
- Filed: 2026-12-13 (#195 contour-hinge study, `backlog/glm/hinge_study/REPORT.md` §6)
- Closed: 2026-12-14. Evidence and the superseding 17-pair tables: `backlog/glm/hinge_study/REPORT.md` §10.

## What was wrong

The typed charts the worktrees link (`data-local/crossband_typed/`, a real directory in a worktree that no longer
exists) were written on 2026-12-08, nine hours before #194's ingest filter. AU439145 therefore carried 375 `WALL`
records (311 `COASTLINE`, 64 `QUAY`) instead of 319, `crossing_audit` reported 27 crossing pairs, and every AU pair
aborted in `delaunayConstrained: crossing constraints unsupported`. The conversion venv was gone too.

## What was done

1. Conversion environment outside the repository: `/tmp/leadline-s57-venv` — pyogrio 0.13.0, geopandas 1.2.1,
   shapely 2.2.0, numpy 2.5.5 on Python 3.14. GDAL comes from the pyogrio wheel; the system `python3` has no
   `pyogrio`.
2. All 24 cells converted into a new `data-local/crossband_typed_194/` with the merged converter
   (`OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON"`, `convert.status` = 24 × 0), AU439145 once more
   through `tools/ingest_s57.py`. The worktree's `data-local/crossband_typed` symlink points at the new directory;
   the old set in the main clone was not touched.
3. `crossing_audit --brief` over the seven coarse charts: 0 crossings each. AU439145 detail: `crossing pairs: 0`
   over 277 385 constraint segments, against 27 in the old copy.
4. All 23 other charts compared with the shared copies **block by block**, not by hash alone: 10 are
   byte-identical, 13 differ only by removed `QUAY` records (open CATSLC 4 piers) with no added wall and identical
   `CONTOUR`/`SOUNDING`/`DEPARE`/`LAND` content. Per-cell removal counts are in `REPORT.md` §10.
5. AU439145 identified, not just regenerated: the new charts give `wall-nodes` 143 400 (US3EC08M), 14 711
   (GR4APP12), 26 986 (JP34NC8G) and 37 297 (AU439145) — exactly the counts in the 2026-12-11/12 logs, where the
   stale copy gave 144 242 and 37 724. §4's corpus content is therefore the filtered one, and only the charts that
   lost pier walls moved in the tables.
6. The four standard lanes re-run over the full frozen 17-pair corpus (naive; default nodes at tensionScale 2.5
   and 10; dense 200 000 / 0.05), `LL_DIAG=1`, `--tension-ref-originals` (opt-in on `master` since #161),
   2500 PCG iterations, each run through `run_capped.sh -m 4096 -t 1500`.
7. Tables, per-chart ratios, AU cost/residual and the list of §4 values that move: `REPORT.md` §10. AU439145
   default nodes 97–105 s / 598–617 MB / holdout residual 3e-11; dense 234–241 s / 1.87 GB / unconverged
   (1.1e-3) at the cap.

## Definition of Done

- [x] `crossing_audit` prints `crossing pairs: 0` for all seven typed coarse charts, AU439145 included.
- [x] `crossband_bench` on AU439145 reaches its summary lines for `naive` and for `canonical` (no exit 134), at
      default and dense nodes, tensionScale 2.5 and 10. This is the open #194 item "typed AU439145 smoke reaches
      surface construction".
- [x] The other 23 regenerated charts are byte-identical to the shared copies, or every difference is listed with
      its cause. 10 identical, 13 differ by removed open-pier `QUAY` records only (the open #194 clause "the other
      six typed coarse charts remain unchanged" — in fact ten of the 23 charts, and every removed wall is a
      CATSLC 4 linear pier).
- [x] The 17-pair corpus tables are recorded with the SHA-256 of the AU439145 chart they were measured on
      (`1b639d8dbc5c238819a3d8fb341ad0e80857b4226eb6945639ec258b9748e913`).
- [x] Nothing under `data/` and nothing in the old typed set was overwritten or deleted.
- [x] No converter change, no tracked pipeline change.

## How to repeat it

The exact four lane commands, the conversion command and the summariser call are in `REPORT.md` §10
"Reproduce". Two properties are checked, not assumed: a second `d25` run of `AU439145__AU5CPT01` writes a
byte-identical `.rec.tsv`/`.iso.tsv`, and the `wall-nodes` counts match the older session's logs.

## Not done here

- #194's own ticket file keeps its open checkbox: the smoke evidence is in `REPORT.md` §10, but closing that
  ticket is its owner's edit, outside this ticket's `Touches`.
- `STATUS.md` was not edited, same reason.
- No gate image of an AU439145 surface was rendered: only the corpus scalars were re-measured.
- The `.iso.tsv` positional metric on the corpus remains unanalysed, as before.
