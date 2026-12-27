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
