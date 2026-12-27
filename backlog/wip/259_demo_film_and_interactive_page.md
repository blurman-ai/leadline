# 259 — Demo: a short film and an interactive page about the geometry engine

- Stage: showcase
- Module: web client / new small modelling module
- Complexity: hard (split when it starts)
- Filed: 2026-12-24 (author)
- Started: 2026-12-25, first stage only (place, licence, sample of 18 s)
- Relates: #255, #258 (channel and its bed), #257 (confidence layer), #118

**The scenario is a draft, not nailed down. Every scene, the order and the place are open for discussion with the author. Do not start before that talk.**

## Goal

Show professional competence in computational geometry to people who build CAD geometry kernels. Dry drawings are boring: one place, one continuous camera flight,
60 to 90 seconds, hardly any text. English captions, others if needed. Beside it a page where the viewer moves the same parameters.

## Draft scenario

| Scene | On screen | Needs |
|---|---|---|
| 1. Riddle | a flat chart: coast, a few isobaths, sparse depths. "This is all we know" | ready |
| 2. Failure | the chart rises into 3D: edges shoot from bank to bank, dams across the channel | ready |
| 3. Nature | a line runs along the middle of the channel, side valleys branch off; banks and pits light up | #255, #118 |
| 4. Birth of the bottom | the mesh rebuilds in a wave, dams break, the surface is drawn tight like cloth | #258 |
| 5. Engineering | an axis, a parametric channel profile swept along it, cut out of the bottom, edge rounded, volume shown; width, depth, slope and radius change live | new module |
| 6. Robustness | close-up of a nearly degenerate case: ordinary arithmetic breaks, exact predicates hold | small scene |
| 7. Honesty | confidence layer, green to red | #257 |
| 8. Proof | wipe: our bottom against a real survey the program has not seen | survey data |

Scenes 5 and 6 are the bridge to CAD: sweep, subtract, round, on a natural surface instead of a cube.

## Rules

- Every frame comes from real output of the program. What is not built yet is not shown, and nothing is faked.
- Do not claim B-Rep, NURBS or general boolean operations; the project does not have them. The subtraction of scene 5 is our own code, not a library.
- Say openly that the code was written with AI agents.
- Place: a chart and a survey whose licence allows publication. NOAA first (US5BALAD, US5BALAE, US5BALAF, US3EC08M are in the corpus); check the terms. Other
  countries only after a check of theirs.
- Clean room as everywhere.

## Open questions for the discussion

1. Which place: beautiful, with a channel, and with a public survey?
2. How long, and is scene 8 or scene 5 the ending?
3. Look: dark and cinematic, or a clean engineering style?
4. Film first, or the page first?
5. Which parameters may the viewer move?

## First step after the discussion

A sample of 10 to 15 seconds with scenes 1 and 2, to judge the style.

## Handoff — 2026-12-27 (next session: script + storyboard first)

### State
- Worktree: `~/projects/leadline/.worktrees/claude-259`, branch `t/259-demo` (HEAD `06bb3b7f`, not pushed; do not touch `master`).
- Engine merged: `5e309698` (`t/302-line-ends`); `build/release/{demo_export,leadline}` rebuilt cleanly.
- Film scripts updated in `6020fa9e`: `tools/demo/film.py` (brighter opening chart, faster soundings/contours/channel draw-in, crisp white channel centerline, slate/sand/green confidence ramp, pulled-back banks/pits camera) and `tools/demo/captions.py` (precomputed masks/fonts, safe margins avoiding title/footer/legend, dark scrim under closing legend).
- Draft 3 rendered and cleaned: `data/demo259/film4/draft.mp4` (33 MB, 1280×720, 24 fps, 1872 frames, `EXIT 0`). Contact sheets: `data/demo259/film4/review3/highlights.jpg` and `sheet_01..04.jpg`.
- Data rebuilt with `5e309698` and current `film_prep.py` (no shoreline around rocks < 100 m): `data/demo259/film4/{export.txt,conf.surface.glb,scene.npz,forms.npz}` (`drawn`: 197458 vertices / 394689 faces, `wall_to_wall 0`, `assumed 49% / bounded 48% / measured 4%`).
- Disk free: ~12 GB (keep ≥ 5 GB free; delete raw frames after mp4/sheets).
- Not run: Draft 3 automated flicker check aborted at frame 1199 because `film/` was deleted mid-read (Draft 1 had 0 spikes > 0.8 across 1872 frames).

### Author feedback on Draft 3 & next task
Author judged Draft 3 boring and not visual. **First deliver ONLY a script + storyboard + split proposal; do NOT render video until the author approves.**
1. Open with the real nautical chart (`data/demo259/sites/lituya/source/US5AK1NB.000`, S-57 via `pyogrio`: 340 `UWTROC`, 110 `OBSTRN`, 114 `LNDARE`, 51 `DEPARE`, 82 `DEPCNT`, lights, names, seabed kinds, leading line); state the drawing is ours.
2. Show the plain triangulation with its 92 bank-to-bank `dams` edges (`scene.npz`).
3. Show the real anisotropic orientation field (`applyStrikeAnisotropy` in `src/interpolate/tension_surface.cpp`: double-angle tangent `(cos 2θ, sin 2θ)` initialized from charted contours, diffused 40 steps on the TIN cotan graph — Merwade et al. 2006), or label clearly if computed from the finished surface.
4. Show the classifier and its evidence (`data/demo259/film4/forms.txt`, `OBJECT` lines: kind, evidence, state, conf, sounding, ring).
5. Show several fixes before/after: `scratch/view3d/infl/d_US5AK1NB_three.txt` (before #301/#302) vs `d_US5AK1NB_i.txt` (now), e.g. `(3362, 6606)` contour end and `(6444, 6609)` teeth beside a long side. Note also the author's uploaded close-up showing a sharp kink in computed contours at the end of a `5.4 m` charted contour near `9.1 m`.
6. Show cross sections (e.g. cut along the longest dam comparing both surfaces).
7. Show confidence on a small patch only (not full-bay).
8. Optional literature list (only works verified in `docs/refs/*_DIGEST.md` and `DECISIONS.md`) and git history by phases (verified from `data/demo259/board/log.txt`: **1253 commits, 44 working days**, 2026-06-19 to 2026-12-27, 132-day pause between 2026-07-21 and 2026-11-30; **212 completed tickets** in `backlog/completed/`; ~200 agent sessions; partial tokens only, clearly marked "at least"). Remove any person/company/vendor names from plots (including the agent legend in `board.py`).
9. Propose what belongs in the main film vs a closing part or second film, with rationale.

### Existing storyboard workspace
- `data/demo259/board/board.py` (draft panels; fails on `GeoDataFrame.plot` without `aspect="auto"` or `"equal"`), `log.txt`, `enc.py`.
- `data/demo259/sites/lituya/source/US5AK1NB.000`.
- Remember: every frame from real output; do not claim better accuracy than plain triangulation (Lituya median error 1.92 m vs 1.93 m); not for navigation; written with AI agents; no names of people or companies; nothing published.
- Limits: memory limits on every program, one Blender at a time, ≥ 5 GB disk free, commit scripts to `t/259-demo`, no push, no new threads.
- Deliverables before stopping for author approval: (a) script table in Russian with English captions, (b) one 1280×720 image per scene + one contact sheet, (c) the split of item 9.

## Handoff — 2026-12-27 (round 2: film paused; chart + Shot Scout reset)

### Decision
**Film production is paused.** Do NOT render more Blender video or matplotlib 3D mockups until the author selects a sparse, public-domain NOAA chart in the 3D Shot Scout and drops real camera bookmarks.

### What worked vs what hit a dead end
- **Worked:**
  - Opening nautical chart rendered from S-57 (`data/demo259/board/p01.png`, script `tools/demo/storyboard.py`).
  - Rolling vertical public-literature credits (`data/demo259/board/p11_credits.png`, `1280×13470`, 263 verified entries from 17 `docs/refs/*_DIGEST.md` files; some long titles still need full multi-line wrapping).
  - Phase-only git history bar chart (`p10.png`, 44 consecutive working days, 1253 commits, 211 `.md` tickets in `backlog/completed/`, no calendar dates, no 132-day pause line, no person/model/vendor names).
  - Local Three.js **3D Shot Scout** (`tools/demo/scout_export.py`, `scout_server.py`, `scout.html`), self-contained using `tools/viewer/vendor/{three.module.js,OrbitControls.js}` with `<script type="importmap">`. Chart overlays (`iso`, `shore`, `main0`, `rings`, `snd`) are now **draped onto exact surface depth** inside `surfGrp`, so they stay glued when changing `Z scale`. Saves camera bookmarks directly to `data/demo259/scout/shots.json`.
- **Dead ends (do not repeat):**
  - **Matplotlib `mplot3d` storyboard panels** look toy-like and misrepresent lighting/camera; do not use matplotlib for 3D scene mockups.
  - **Lituya Bay (`US5AK1NB.000`)** is **too dense** (`692` soundings / `72.6 km²` = `9.53 snd/km²`) to demonstrate sparse-chart dams or sparse-zone confidence clearly. Keep it only as a note that dense charts already look good, not as the hero proof case.
  - **Rule check (`BRIEF.md §7`):** Never include the `1.92 m vs 1.93 m` comparison or judge the product against naive triangulation (the previous handoff note caused it to leak onto a panel — remove it from future drafts).
  - **Before/after bugfix panels (`#301/#302`)**: explicitly dropped by the author.

### Sparse public-domain NOAA chart search (from `ENCProdCat.xml`)
Scanned 462 `US5` narrow-channel cells, downloaded 16 to `/tmp/noaa_scan/` (comparison: `data/demo259/board/noaa_candidates.png`). **None of the 4 previewed cells are suitable — do not use them:**
- `US5TK2J2`, `US5TF3R3`: two disconnected dense insets separated by empty ocean.
- `US5TE4T1`: almost no land, open reef/water, not a clear channel between banks.
- `US5AK1KU`: stitched-in seam with a different-scale/density inset in the SE corner.
- **Filter criteria for the next search (must pass all before showing to the author):**
  1. Single contiguous coverage (no multiple insets, no density/scale seams).
  2. Real land on **both** sides of a clear channel/passage.
  3. Genuinely sparse soundings inside the channel (and `CATZOC C/D/U`).
  4. Visually inspected before proposing.
- **Local non-US reference (license unchecked, internal testing only):** `NO5D1311.000` (`0.23 snd/km²`, 253 soundings, 103 contours), `NO5D1211.000` (`2.88 snd/km²`).
- **Saved Lituya Bay bookmark** (`data/demo259/scout/shots.json`): `"во здесь хорошо видны дамбы, но не оси кнланала"`, `cam [5401, 2356, 48] → [5489, 2292, 41]`, `zScale: 9`, `lightAz: 85`.

### Next-session sequence (clean context)
1. Search `ENCProdCat.xml` (e.g. remaining `US5AK` / `US4AK` cells) using the 4 strict filter criteria above and visually inspect candidates before showing any to the author.
2. Verify/copy the chosen `.000` into `data/demo259/sites/<name>/source/`, run the engine pipeline (`demo_export` + `film_prep.py`) to confirm real bank-to-bank dams, channel axis, landforms, and confidence falloff.
3. Export that chart into `data/demo259/scout/` via `tools/demo/scout_export.py`, start `scout_server.py`, expose port via `bb connect expose`, and let the author place **real camera bookmarks** (`shots.json`) for: coarse TIN, dams along channel, banks/pits, channel axis, confidence patch.
4. Only **after** `shots.json` is approved, render **one single hero Blender frame per bookmark** (no full video yet) — starting with coarse TIN + sweeping light and dams along channel.
5. Expand `p11_credits.png` so long titles wrap without truncation.

### Files touched (uncommitted on `t/259-demo`, no push)
- `tools/demo/storyboard.py` (staged)
- `tools/demo/scout_export.py` (untracked)
- `tools/demo/scout_server.py` (untracked)
- `tools/demo/scout.html` (untracked)
- `backlog/wip/259_demo_film_and_interactive_page.md` (this handoff)
- Generated (gitignored): `data/demo259/board/{p01..p10.png,p11_credits.png,p11_top.png,sheet.jpg,noaa_candidates.png}`, `data/demo259/scout/*`.
- Note: `scout_server.py` on port `8791` was stopped during restart; restart when needed.

## Handoff — 2026-12-27 (round 3: verified sparse shallow NOAA hero chart + mandatory animated swath-profile scene)

### Mandatory film scene (author explicitly requested not to lose)
Add a **dynamic/animated longitudinal swath-profile scene** (synchronized with a moving marker on the map / 3D camera along the channel axis) showing **before / without-beds / after** right across a dam bundle:
- Reference frame: `/tmp/noaa_sparse_deep_search/US5LMOEE_dam_jump_zoom.png` (top: map with axis `A1` + red naive dam edges `D1..D11`; bottom: inverted-depth longitudinal profile `naive` red flat wall `3.60 m` → `off` yellow dashed `~3.8 m` → `on` cyan product `5.10 m`, shaded removed dam volume, vertical `Δz = 1.50 m` arrow at `s = 1690 m` / `D3`).
- Full-axis reference: `/tmp/noaa_sparse_deep_search/US5LMOEE_swath_profile.png` (`9 744 m`, `32` naive dam crossings, ±40 m swath).
- Why this scene matters: a `wall_to_wall == 0` edge count alone does not prove depth actually improved; the animated profile shows the **exact physical dam height removed (`Δz`)** along the channel. Also shows honestly if any flat shelf remains (e.g. `s = 4100..5900 m` under investigation in `@thread:thr_rv8iunk2yw`).

### Verified shallow (`≤ 50 m`), sparse, single-coverage public-domain NOAA candidates
Screened 4576 `US3/US4/US5` cells (`M_COVR p=1`, `fill=1.00`, `M_CSCL=0`, visually inspected):
1. **`US5LMOEE` — Atchafalaya Bay** (strongest hero candidate): `1:22,000`, `0.6–6.3 m` (layers max `9.1 m`), `1.40 snd/km²` (`53` snd), `CATZOC B,C,U`, **`357 → 0 → 0`** naive/off/on dams (`503` all levels), `#238: 7`, `#118: 81`, `pairs: 66`. Preview: `/tmp/noaa_sparse_deep_search/US5LMOEE_preview.png`.
2. **`US5FL7JY` — Entrance to Suwannee River** (great `#238` stress test): `1:22,000`, `0.1–4.5 m` (max `5.0 m`), `2.48 snd/km²` (`86` snd), `CATZOC B,C,D,U`, **`371 → 7 → 0`** dams, **`#238: 0`** vs `#118: 36`, `pairs: 16`. Preview: `/tmp/noaa_sparse_deep_search/US5FL7JY_preview.png`.
3. **`US5VA1JV` — Magothy Bay and The Thorofare**: `1:22,000`, `0.6–7.3 m` (max `18.2 m`), `1.28 snd/km²` (`24` snd), `CATZOC B,D`, **`98 → 0 → 0`** dams, `#238: 1`, `#118: 74`, `pairs: 34`. Preview: `/tmp/noaa_sparse_deep_search/US5VA1JV_preview.png`.

### Key architecture findings (do not gloss over in film)
- In the engine (`src/densify.cpp`), `#118` (`findThalwegs`) currently runs **after** `buildTensionSurface` (diagnostic/output only, does NOT affect the mesh).
- Real dam removal on sparse charts comes from node insertion + relaxation (`naive` → `off`) plus **`#255`/`#258` (`findChannelBeds(chart, baseTin, forms.channels)`)** (`off` → `on`).
- `#238` (`detectChannelAxesTiled`) fragments across both dam necks on `US5AK2HT` (`y ≈ 6850`, `y ≈ 2900`) and returns `0` axes on `US5FL7JY`.

### Active parallel sub-sessions on `legion`
- `thr_vwr54ebc4e` (Devin `swe-2-1-medium`): fix `#238` fragmentation on `US5AK2HT` in `.worktrees/fix-238-axes`.
- `thr_rv8iunk2yw` (OpenCode `opencode-go/deepseek-v4.1-flash`): build permanent longitudinal swath-profile tool + diagnose `s = 4100..5900 m` `3.60 m` plateau on `US5LMOEE` in `.worktrees/swath-profile`.

## Handoff — 2026-12-27 (round 4: complete inventory, merged fixes, ready for shot selection)

### Merged to `origin/master` (`4517ace7`, `ctest 3/3 PASSED`, `pre-push: GREEN`)
1. **`t/238-axis-fragmentation`** (`f8a5bd40`) — `#238` finite-depth gap bridging with shallow sounding/isobath barriers + width-scale endpoint tangent.
   - `US5AK2HT`: 4 broken N–S pieces (`126 + 245 + 29 + 88`) → **1 continuous axis `n=581` (`8 397 m`)**, false east bend removed (`max x`: `5279.8 → 4992.0 m`).
   - `US5AK1NB` (Lituya Bay): entrance channel `240 + 116` → **`n=349`**. `US5VA1KT`: byte-identical.
2. **`t/swath-profile`** (`b0ba9f4a`) — permanent diagnostic tool `tools/swath_profile.py` (longitudinal swath/cylinder profile along any axis comparing `naive` / `off` / `on`, dam crossings, `Δz` bump heights, and flat-plateau detection).
3. **`t/fix-depare-clamp`** (`1873449b`) — `clampToDepare` fix letting exact dredged `DEPARE` floors (`DRVAL1 == DRVAL2`) pull free vertices down past the contour cap.
   - `US5LMOEE`: `depareClamped` **`24 → 538`**, false `1.8 km` `3.60 m` shelf at `s = 4100..5900 m` dropped to median **`5.56 m`** (`[4.71, 5.80] m`), `1000/1000` `leadline_tests` passed.

### Follow-up ticket filed
- **`backlog/new/304_channel_axes_fallback_from_pairs.md`** — `#238 = 0` axes on `US5FL7JY` (Suwannee River): west branch dropped by `closedChainRejected`, east branch has `0 m` P1 depth at 164/193 water points. Minimal fix: reuse `#255` pairs / `ChannelNet` (`ThalwegRank::Channel`, `channelsOnly`) in `classifyChart` with status `Insufficient`.

### Complete asset inventory (all paths on `legion`)
1. **Literature-backed visual catalog (67 verified techniques, 201 A/B/C options, citations on every PNG & in Markdown):**
   - `data/demo259/film_visual_ideas/CATALOG.md`
   - `data/demo259/film_visual_ideas/contact_sheet.png` + `01..67_*.png` (`1500×520`)
   - Priority 5 frames: `30A` (chord axis + longitudinal profile), `21A` (rim constraint removes false pit), `22A` (three curved micropatches), `01A` (exact predicate microscope), `55A` (confidence falloff).
2. **Verified shallow (`≤ 50 m`), sparse, single-coverage public-domain NOAA charts:**
   - **`US5LMOEE` (Atchafalaya Bay, hero candidate):** `data/demo259/board/US5LMOEE_preview.png` (`1.40 snd/km²`, `CATZOC B,C,U`, `357 → 0 → 0` dams, `#238: 7`, `#118: 81`, `pairs: 66`). Source cached: `/tmp/noaa_search3/keep/US5LMOEE/US5LMOEE.000`.
   - **`US5FL7JY` (Suwannee River, `#304` test case):** `data/demo259/board/US5FL7JY_preview.png` (`2.48 snd/km²`, `371 → 7 → 0`, `#238: 0`, `#118: 36`, `pairs: 16`).
   - **`US5VA1JV` (Magothy Bay / Thorofare):** `data/demo259/board/US5VA1JV_preview.png` (`1.28 snd/km²`, `98 → 0 → 0`, `#238: 1`, `#118: 74`, `pairs: 34`).
   - Note: `US5AK2HT` (`65.8 m`, `data/demo259/sites/duncan_ak2ht/`) is kept only as a `#238` fragmentation regression chart (above the `50 m` film rule).
3. **Mandatory animated swath-profile reference plots:**
   - `data/demo259/board/US5LMOEE_dam_jump_zoom.png` (`D1..D11`, `naive 3.60 m → on 5.10 m`, `Δz = 1.50 m`)
   - `data/demo259/board/US5LMOEE_swath_profile.png` (full `9 744 m` axis)
   - `data/demo259/board/US5LMOEE_depare_fix_compare.png` (before/after `clampToDepare` fix on `s = 4100..5900 m`)
4. **`#238` before/after diagnostic plots:**
   - `data/demo259/board/ak2ht_axes_diag.png`, `data/demo259/board/ak2ht_dams_vs_axes.png`
   - `.worktrees/fix-238-axes/scratch/fix238/{ak2ht_axes_compare.png,ak1nb_axes_compare.png}`
5. **Earlier storyboard assets (Lituya Bay `US5AK1NB`, kept for style/history/credits only):**
   - `data/demo259/board/{p01.png,p10.png,p11_credits.png}`
   - Shot Scout tools in `tools/demo/{scout_export.py,scout_server.py,scout.html}` (untracked/modified on `t/259-demo`; export directory `data/demo259/scout_US5LMOEE/` needs a fresh re-export from `origin/master` `4517ace7`).

### Remaining steps before Blender rendering
1. Author picks frames from `CATALOG.md` (start with `30A, 21A, 22A, 01A, 55A` + mandatory animated swath profile).
2. Rebuild `demo_export` + `leadline` on `master` (`4517ace7`), re-run `US5LMOEE` (with `clampToDepare` and `#238` fixes), re-export to `data/demo259/scout_US5LMOEE/`, restart `scout_server.py`, and drop final camera bookmarks (`shots.json`).
3. Render **one hero Blender frame per bookmark** (no full video yet) for visual approval.
4. Optional: implement ticket `#304` (`US5FL7JY` pair-geometry fallback in `classifyChart`).
5. Wrap long titles in `p11_credits.png` so none are truncated.
6. Clean-room reminder: never use `RU5NTL01.000`, never compare accuracy vs naive triangulation (`BRIEF.md §7`), no person/company/model/vendor names on plots.

