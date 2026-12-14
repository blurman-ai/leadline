# 196 — Typed corpus is stale after #194: AU439145 aborts, 3 of 17 corpus pairs unmeasured

- Stage: 4 (corpus inputs)
- Module: INGEST / VALIDATE
- Complexity: quick_win — no code change expected: 24 conversions with the merged converter, `crossing_audit`, 12 bench runs (3 pairs × naive and three canonical lanes); the real cost is recreating the conversion environment (pyogrio)
- Depends on: — (#194's filter is on `master`: `a201127`, `19acda2`)
- Blocks: every 17-pair corpus claim — the #170 re-decision, #195, and the corpus tables of `backlog/glm/hinge_study/REPORT.md`
- Wave: corrective
- Touches: `data-local/` only (gitignored, regenerable); a tracked file only if a harness hard-codes the old path
- Executor: agent
- Filed: 2026-12-13 (#195 contour-hinge study, `backlog/glm/hinge_study/REPORT.md` §6)

## Goal

Every study that runs the frozen 17-pair corpus gets a measurable AU439145 again: the typed charts are
regenerated with the post-#194 converter, `crossing_audit` reports 0 crossings on all seven coarse charts, and
the three AU pairs have numbers in the standard lanes.

## Why (evidence, 2026-12-13)

- The copy that worktrees link (`data-local/crossband_typed/AU439145.chart`, a real directory in
  `.worktrees/170/`; SHA-256 `664ecc8229c29e4e…`) is the pre-filter chart. It has 375 `WALL` records (311
  `COASTLINE`, 64 `QUAY`); the filter ignores 56 open pier lines (#194: `ignored_open_pier(rows=56 lines=56)`),
  and #194's regenerated chart had 319 (311 + 8).
- `crossing_audit` on it: 27 pairs (`DEPCNT@0 × WALL` 14, `DEPCNT@2 × WALL` 9, `DEPCNT@5 × WALL` 1,
  `WALL × WALL` 3) — the same 27 that #194 classified.
- `crossband_bench` on any AU439145 pair ends with `terminate called after throwing an instance of
  'std::runtime_error'`, `what(): delaunayConstrained: crossing constraints unsupported (v1, single chart)`,
  exit 134 — for `naive` and for `canonical`, at tensionScale 2.5 and 10, 250 and 2500 PCG iterations, default
  and dense nodes.
- The chart-to-CDT code is `master`'s: `git diff --stat origin/master..HEAD -- src/cdt_input.cpp src/cdt.cpp
  src/chart.cpp src/quantizer.cpp tools/enc_to_chart.py tools/ingest_s57.py tools/s57_slcons.py` is empty on
  the branch that measured it.
- #194 validated its fix on a worktree-local copy (`crossing pairs: 0` over 277 385 constraint segments) in a
  gitignored `data-local/crossband_typed_194/` that no longer exists: no filtered copy is on the machine now.
- The conversion environment is gone too (`/tmp/leadline-s57-venv`; the system `python3` has no `pyogrio`).
- Consequence: `AU439145__AU5CPT01` (tune split) and `AU439145__AU5HAS01`, `AU439145__AU5HIN01` (hold-out
  split) are unmeasured, and AU439145 is the largest chart of the corpus (#170 measures cost on it).
- The typed set the 2026-12-11/12 runs used is not this one, and it is gone (`leadline_glm_night_floors/`): with
  no committed change to the chart-to-CDT code in between, their logs give `wall-nodes` 143 400 for US3EC08M
  against 144 242 on the shared set, and 37 297 for AU439145. The two sets differ on at least two charts, so
  numbers measured on them are not comparable there.
- Side finding: the main clone's `data-local/crossband_typed` is a dangling symlink (its target
  `/home/localadm/projects/leadline_glm_night_floors/data-local/crossband_typed` does not exist).

## Scope

1. Recreate the conversion environment outside the repository (a venv with `pyogrio` and `geopandas`).
2. Convert all 24 cells into a **new** directory, for example `data-local/crossband_typed_194/`:
   `OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" python tools/enc_to_chart.py
   data/enc/crossband/CELL.000 data-local/crossband_typed_194/CELL.chart`; AU439145 once more through the
   legacy `tools/ingest_s57.py`, as #194 did.
3. `crossing_audit --brief` over the seven coarse charts.
4. Compare the other 23 charts with the shared copies.
5. Point the working worktree's `data-local/crossband_typed` symlink at the new directory. It is a symlink per
   worktree, so nothing is overwritten and the old set stays for the reports that were measured on it.
6. Measure the three AU pairs in the standard lanes: naive; canonical with default nodes at tensionScale 2.5
   and 10; dense (`--sched-budget 200000 --sched-spacing-width 0.05`); all with `LL_DIAG=1` and the wall time
   and RSS recorded.
7. Corpus tables over 17 pairs, both splits: an addendum to `backlog/glm/hinge_study/REPORT.md` §4, or to
   wherever the corpus summary lives when this ticket is done.

## Definition of Done

- [ ] `crossing_audit` prints `crossing pairs: 0` for all seven typed coarse charts, AU439145 included.
- [ ] `crossband_bench` on AU439145 reaches its summary lines for `naive` and for `canonical` (no exit 134).
      This is the open #194 item "typed AU439145 smoke reaches surface construction".
- [ ] The other 23 regenerated charts are byte-identical to the shared copies, or every difference is listed
      with its cause (the open #194 clause "the other six typed coarse charts remain unchanged").
- [ ] The 17-pair corpus tables are recorded with the SHA-256 of the AU439145 chart they were measured on.
- [ ] Nothing under `data/` and nothing in the old typed set was overwritten or deleted.
- [ ] If the converter has to change: tests and a DECISIONS entry. Otherwise no tracked file changes.

## Rules

- No CDT change: crossing constraints stay unsupported in v1 (BRIEF.md §8.1); the fix is at ingest, as #194
  decided.
- Heavy runs through a capped launcher, at most two at a time (`backlog/glm/hinge_study/run_capped.sh` is one).
- Name the chart set by hash next to every number: AU-pair results before and after this ticket are not
  comparable.
