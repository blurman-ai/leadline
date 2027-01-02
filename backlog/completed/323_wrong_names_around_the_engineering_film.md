# 323 — The film material names code and defaults that the product does not use

- Stage: showcase
- Module: film tools, docs
- Complexity: quick_win
- Filed and started: 2027-01-02, from the findings of the ZCode session on #259
- Touches: `tools/film/methods.py`, `docs/PARAM_FLAG_AUDIT.md`, `tools/isobath_corners.cpp` (usage text only)

An engineer who checks the film against the code must find what the film says.

## What is wrong

1. **The sheet of methods.** The square "Edge flips, Lawson 1977" points to `LiveCdt::insert`, `legalizeEdge`. The product surface is
   built by `delaunayConstrained`: Bowyer–Watson insertion (`buildDelaunay` in `src/cdt.cpp`), then the charted lines. `LiveCdt` serves the
   scheduler and the lab relaxation.
2. **The other fourteen squares** have not been checked the same way. One is visibly old: "Smooth crossing" names the branch `t/259-kink`.
3. **The flag audit.** `docs/PARAM_FLAG_AUDIT.md` is of 2026-12-21. A note at its top lists what changed; the tables still hold the old
   defaults and lack the rows `--tension-channel-beds`, `--tension-limit-extrema`, `--tension-curved`.
4. **`isobath_corners`** accepts `--naive`, and its usage text does not say so.
5. **`build/release/leadline` in the main clone** is of 2026-12-15 and prints old defaults (`--tension-scale` 2.5; the source says 2).

## Done when

- [x] The square shows insertion with its cavity: a new point, the circles of the triangles around it, the triangles whose circle holds the
      point, the new fan. Name and source: Bowyer 1981, Watson 1981. The circles are computed from the drawn points. References as in
      `DECISIONS.md`. Same size, colours and type as the other squares; the label fits (`methods.py` stops if not).
- [x] For each of the fifteen squares the named file and function exist on `master` and are reached by the product with its default
      settings. The result is a table in this ticket: square, call path, verdict. A square that fails is corrected, or listed here with a
      question if the right method is not clear.
- [x] `methods.py still` gives the sheet; it was looked at in full size. The image goes to `gates/323_methods_sheet/` (ignored by git).
- [x] Every default and row in the flag audit equals `leadline params --json` of a fresh build, compared by a command whose output is in this
      ticket. The note at the top says what the tables now show.
- [x] The usage text of `isobath_corners` names `--naive`; the output of a run with it on a fixture chart is in this ticket.
- [x] `build/release` in the main clone is rebuilt without touching its sources, and prints `--tension-scale` 2.
- [x] `scripts/check.sh` is green.

## Fifteen-square audit (`master` / `9f81b552`, default `SurfaceMethod::Tension`)

| # | Square | Named call path (after fixes) | Verdict |
|---|---|---|---|
| 1 | Charted lines kept (Anglada 1997) | `buildSurface` -> `buildTensionEntry` -> `buildBaseTin` (`src/densify.cpp:92`) -> `delaunayConstrained` (`src/cdt.cpp:993`) -> `insertConstraints` (`src/cdt.cpp:969`) | OK |
| 2 | Delaunay insertion (Bowyer 1981, Watson 1981) | `delaunayConstrained` (`src/cdt.cpp:1003`) -> `buildDelaunay` (`src/cdt.cpp:903`, BFS cavity) | FIXED (was Lawson 1977, `LiveCdt::insert, legalizeEdge`, not used by default surface) |
| 3 | Exact predicates (Shewchuk 1997) | `buildDelaunay` / `insertConstraints` -> `orient2d` (`src/predicates.cpp:194`), `inCircle` (`src/predicates.cpp:203`, 256-bit `wideInCircle` fallback) | OK (see Question 2) |
| 4 | Finer triangles (Ruppert 1995) | `buildTensionEntry` -> `buildTensionSurface` -> `prepareTensionMesh` -> `addGradedVertices` (`src/interpolate/tension_surface.cpp:2969`) -> `gradedMesh` (`src/interpolate/graded_mesh.cpp`) | OK |
| 5 | Elastic sheet (Smith & Wessel 1990) | `buildTensionEntry` -> `buildTensionSurface` (`src/interpolate/tension_surface.cpp:3173`) -> `solveTensionSurface` (`src/interpolate/tension_surface.cpp:3147`) | OK |
| 6 | Cubic patches (Clough & Tocher 1966) | `curvedFacets = true` -> `curveFacets` -> `curveTin` (`src/interpolate/curved_tin.cpp:940`) -> `cloughTocherMicros` (`src/interpolate/clough_tocher.cpp:229`); `drawTin` (`src/interpolate/curved_tin.cpp:967`, called from `src/densify.cpp:169`, `src/cli/export_cmd.cpp:184`, `src/cli/viewer_export.cpp:71`) | OK (see Question 3) |
| 7 | Monotone slope (Fritsch & Carlson 1980) | `fcNormalWeight = 4.0` -> `solveFieldInSpace` -> `penaltiesOf` (`src/interpolate/tension_surface.cpp:2223`) -> `buildFcPenalty` (`src/interpolate/tension_surface.cpp:1165`) | OK |
| 8 | Shore profile (Dean 1991) | `adaptiveDepthPower = true`, `depthPower = 1.0` -> `solveAndClampDepths` -> `estimateAdaptiveDepthPower` (`src/interpolate/tension_surface.cpp:2742,1179`) -> `solveFieldInSpace` -> `transformPowerSpace` (`src/interpolate/tension_surface.cpp:2256,2258,2269,1639`) | OK |
| 9 | Headland and bay (Munk & Traylor 1947) | `planCurvGain = -0.5` -> `fcSlopesOf` (`src/interpolate/tension_surface.cpp:1067`) -> `bendToDeep` (`src/interpolate/tension_surface.cpp:868`) -> `fcNormalSlope` (`src/interpolate/tension_surface.cpp:1077,1143`) | FIXED (was nonexistent `computeContourBendToDeep`) |
| 10 | Along the shore (Merwade et al. 2006) | `anisoGain = 1.0` -> `solveAndClampDepths` -> `applyStrikeAnisotropy` (`src/interpolate/tension_surface.cpp:2735,1408`) | OK |
| 11 | Channel middle (Prasad 2007) | `channelBeds = true` -> `prepareTensionMesh` -> `layChannelBeds` -> `findChannelBeds` (`src/interpolate/tension_surface.cpp:2887`, `src/geomorph/channel_bed.cpp:542`) -> `channelMiddle` (`src/geomorph/channel_bed.cpp:469,504`, `src/geomorph/channel_middle.cpp:138`) | OK (see Question 3) |
| 12 | Deep axis (Thibault & Gold 2000) | `leadline viewer-export` (`src/cli/product_registry.cpp:19`, `src/cli/viewer_export.cpp:150`) -> `emitThalweg` (`src/export/viewer_data.cpp:730`) -> `thalwegFromChart` (`src/geomorph/skeleton.cpp:406`) -> `thalwegOnFlats` (`:458`) + `contourSkeleton` (`:70`) | QUESTION (not reached by `densify`/`export`; see Question 1) |
| 13 | No invented pit (Jacobson et al. 2012) | `limitExtrema = true` -> `solveAndClampDepths` -> `takeOutUnchartedExtrema` -> `limitUnchartedExtrema` (`src/interpolate/tension_surface.cpp:2716`, `src/interpolate/extremum_limiter.cpp:755`) | OK |
| 14 | Smooth crossing (Fritsch & Butland 1984) | `curveTin` -> `Patches` ctor -> `joinAcrossLines` (`src/interpolate/curved_tin.cpp:83,328`) -> `joinSlopesAcrossLevelLines` (`src/interpolate/level_line_slope.cpp:132`) -> `monotoneSlope` (`:119,145`) | FIXED (dropped stale `(t/259-kink, 5e038327)`) |
| 15 | Confidence (Amante & Eakins 2016) | `buildSurface` (`src/densify.cpp:978`) -> `attachIsoConfidence` (`:493`) -> `ConfidenceField::attach` (`src/geomorph/confidence.cpp:480`) -> `at` (`:287,310`) / `between` (`:272`) -> `support` (`:249`); also `leadline export` (`src/cli/export_cmd.cpp:304`) -> `setConfidence` -> `supportAt` (`src/export/support_midpoints.cpp:144,167`) | OK |

## Verification evidence

### 1. Methods sheet (`tools/film/methods.py`)

Commit: `e9b13eba` (`film(#323): replace Lawson edge-flip square with Bowyer-Watson insertion`).

- New square 2 (`Delaunay insertion`, `Bowyer 1981, Watson 1981`, `src/cdt.cpp: buildDelaunay`): 7-vertex strictly Delaunay patch, 3 bad triangles whose computed circumcircles contain the new point `(0.04, -0.02)`, 2 good neighbour triangles whose computed circumcircles exclude it, 5-edge cavity refilled by the new fan.
- Citations from `DECISIONS.md`: `The Computer Journal 24(2):162–166, 167–172`; `https://doi.org/10.1093/comjnl/24.2.162; https://doi.org/10.1093/comjnl/24.2.167`.
- Rendered to `gates/323_methods_sheet/met.png` (ignored by git) and inspected at full resolution (`1920x1080`). Both labels fit (`Delaunay insertion` 551.6/628 px, `Bowyer 1981, Watson 1981` 618.2/628 px).
- Stale reference check: `git grep -n -E 'computeContourBendToDeep|LiveCdt::insert|legalizeEdge|Lawson 1977|t/259-kink|5e038327' tools/film/methods.py` returned no matches.

### 2. Flag audit (`docs/PARAM_FLAG_AUDIT.md`)

Commit: `43fde6c3` (`docs(#323): sync PARAM_FLAG_AUDIT.md with leadline params --json`).

Comparison against `./build/check/leadline params --json` (checking `(key, default, group, citation)` for every non-`delete` row):

```text
git_describe=e9b13eba live_rows=32 doc_active_rows=32 ui_keys=['interval', 'maxDepth', 'denseEdgeM', 'sparseEdgeM', 'maxStride', 'adaptive']
missing=[] extra=[] diffs=[]
MATCH: all 32 active rows and defaults match leadline params --json
```

### 3. `isobath_corners` usage text and `--naive` run

Commit: `907578bb` (`fix(#323): document --naive in isobath_corners usage text`).

```text
$ ./build/check/isobath_corners
usage: ./build/check/isobath_corners CHART [--step M] [--max M] [--list] [--limit N] [--dump FILE] [--naive] [surface flags]

$ ./build/check/isobath_corners tests/fixtures/real/enc_us5ny1cm_sub.chart --naive --step 5 --max 50
enc_us5ny1cm_sub.chart nodes=127  kink_shore=0.0 kink_open=1.6 km=47 none=23/16/12/8 source_break=11/10/9/5 source_line=0/0/0/0
```

### 4. Main clone `build/release/leadline`

Before rebuild (`2026-12-15`, `git_describe: 3411ca9`, 52 rows):

```text
  --tension-scale = 2.5
  --tension-max-free = 40000
  --tension-odt = 3
  --tension-pcg = 250
```

After `cmake --build /home/localadm/projects/leadline/build/release --target leadline -j $(nproc)` (main clone sources, branch `master` at `9e8e726e`, and `scratch/` untouched):

```text
git_describe: 9e8e726e rows: 32
  --tension-scale = 2
  --tension-max-free = 0
  --tension-odt = 0
  --tension-pcg = 5000
  --tension-channel-beds = True
  --tension-limit-extrema = True
  --tension-curved = True
```

### 5. `scripts/check.sh`

```text
format: OK
cppcheck: OK
lizard: OK
stage: OK
stage control: OK
surface-rules: OK (19 names verified, worktree)
surface-rules control: OK
archcheck: physical-design GREEN (20 violation(s) (FUNC.COGNITIVE_COMPLEXITY: 20); non-gating advisories only)
build: OK
100% tests passed, 0 tests failed out of 3 (21.18 sec: leadline_tests, s57_slcons_filter, gallery_profile_parity)
pre-push: GREEN
clang-tidy: 190 files, 179 unchanged since their last report
ALL GATES GREEN
```

## Closed 2027-01-02

Merged as `13589d2a`; `tools/film/methods.py` then moved to the film repository with the films. Answers to the questions: 1, the square goes to `findThalwegs` and Favalli & Pareschi 2004, its header names that source, and
is redrawn with the engineering film. 2, Shewchuk stays as the basis of the exact sign. 3, the conference and the journal paper of Prasad are the same method; the schema is not changed. 5, the restored `sheet.npz` was not the old one (kinks at the
corners, other contours); the accepted frames are intact and the new film uses them.

## Questions

1. **Square 12 ("Deep axis", Thibault & Gold 2000).** `emitThalweg` -> `thalwegFromChart` -> `contourSkeleton`/`thalwegOnFlats` is reached by product CLI `leadline viewer-export` (`src/cli/viewer_export.cpp:150`, synthetic seabed scene), not by `leadline densify` / `leadline export`. Those chart runs call `findThalwegs` (`src/densify.cpp:870`, `src/geomorph/expected_thalweg.cpp:492`), which uses `ChannelNet` / `channel_ways.cpp` (Prasad 1997 chordal axis) plus `flatDrains`. Should square 12 stay on the `viewer-export` path or be retargeted to `findThalwegs`?
2. **Square 3 ("Exact predicates", Shewchuk 1997).** `orient2d` and `inCircle` exist and are reached, but `src/predicates.cpp` uses exact 128-bit / signed 256-bit integer determinants rather than Shewchuk's floating-point adaptive expansions (noted in `NOTE["Exact predicates"]`). Confirm keeping Shewchuk 1997 as the published basis.
3. **Citation mismatches with `src/params/param_schema.cpp`.** `--tension-curved` cites `kosinka-cashman-2015` in `param_schema.cpp` while square 6 cites `Clough & Tocher 1966`; `--tension-channel-beds` cites `prasad-1997` (conference paper) while square 11 cites `Prasad 2007` (journal paper). Neither was altered here.
4. **Dangling symlinks in `259-*` worktrees.** Several `data/film259_style/` entries point to a deleted `thr_ubhqsmvvfy-1` directory. `data/film323/` was assembled from `data/film259_world/`, `259-methods/data/film259_style/met/`, `259-sheet/data/film259_style/sheet.npz`, `259-clear/data/film259_style/lituyap8.npz`, and `data/demo259/cand/US5SC1LO.chart` (with `cooperport.npz` substituting for the missing `cooper.npz`). Against `data/film259_world/met.png`, cards 1, 3, 4, 6–12, and 14 have `max_diff=0`; card 13 has `mean_diff=0.032`; card 5 uses `259-sheet`'s `xy/sheet/F` mesh; card 15 uses `cooperport.npz`.
5. **Accidental overwrite and restore of `data/film259_world/in/sheet.npz`.** Running `np.savez` on `data/film323/sheet.npz` followed its initial symlink into `data/film259_world/in/sheet.npz`. The symlink was immediately removed and `data/film259_world/in/sheet.npz` was restored with the 8 untouched arrays from `259-sheet/data/film259_style/sheet.npz` plus the recomputed 121×121 grid `P, b` linearly interpolated on `(xy, F, sheet)` (514,002 bytes, `b` in `[8.0, 40.0]`, center `23.7218 m`).

## Not in this ticket

The finished navigation film is not rendered again: the author decides that. The screenplays, the surface and its defaults are not changed.
