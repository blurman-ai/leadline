# 158 — Clean-Data Reach Study of `tension_surface`: Close vs. Far, Parameter Sensitivity, and Moving Bad Reaches

- Stage: 4 (interpolation & surface reconstruction)
- Module: INTERPOLATE / VALIDATE
- Complexity: medium — resumable parameter sweep over `tools/naive_worst_probe` + `tools/crossband_bench` on 3–6 real ENC charts, per-reach zoom rendering, and optional prototype of alternative operators in `backlog/glm/tension_study/prototypes/`
- Depends on: `tension_surface` (`4fa6281`), `holdOutLevel` `DEPARE` widening (`ca81fd4`), `filterRedundantDepare` (`src/chart.{h,cpp}`)
- Blocks: next surface-operator decision (spatially-varying tension vs. contour-strike anisotropy vs. $p$-Laplacian/AMLE)

---

## Why This Ticket Exists (Reset After Invalid Run)

The previous overnight run (`backlog/glm/tension_study/REPORT.md` @ `ca81fd4`) was **invalidated by a data-preparation bug**: `DEPARE` polygons duplicating charted `DEPCNT` contours were passed straight into `DepareIndex` and were not widened when `holdOutLevel` removed the target contour, leaking the hidden isobath into the holdout bench and masking true parameter sensitivity.

Both root causes are now fixed in `master`:
1. `filterRedundantDepare()` (`src/chart.{h,cpp}`) strips `DEPARE` polygons whose `[zmin, zmax]` duplicate existing contours/shoreline before triangulation and clamping.
2. `widenHeldOutDepares()` (`src/validate/strip_bench.cpp`) widens any remaining `DEPARE` touching the held-out level.

This ticket restarts the study **cleanly from scratch** on leak-free data, focused on concrete reaches and visual proof rather than giant aggregate tables.

---

## Questions to Answer (Direct, Concrete, Visual)

1. **Q1 — Where does `tension_surface` land close vs. far from the hidden isobath?**
   On real ENC charts (`GR4APP12`, `US3EC08M`, `GR3CFQQK`; optionally `AU439145`, `JP34NC8G`), identify **5 concrete "close" reaches** and **5 concrete "far" reaches** (1 km segments along the hidden isobath). For each reach, report:
   - Chart, holdout level, `(x, y)` centroid, strip width, nearest interior `SOUNDG` distance, bend angle, and error in metres (`naive` vs. default `tension_s2.5`).
   - A small rendered zoom crop (`gates/158_*.png` or `backlog/glm/tension_study/crops/*.png`) showing visible `l1`/`l2` contours, `SOUNDG`, hidden truth contour, and reconstructed contour.

2. **Q2 — Which parameters actually move the reconstructed isobath (without `DEPARE` leakage)?**
   Sweep `TensionSurfaceParams` via `--tension-scale` (`0.5, 1.0, 2.5, 5.0, 10.0`), `--tension-density 3.0 --tension-max-free 60000`, `--tension-odt 0`, `--tension-pcg 500`:
   - Report honest deltas on hidden-isobath `recon`/`ref` mean & p95, contour smoothness (`turn_deg`, `comps`, `tiny`), and Band-5 `SOUNDG` guard (`b5_rmse`, `b5_p95_over`).
   - Identify which knobs meaningfully move the contour vs. which are inert.

3. **Q3 — Can changing parameters (or an alternative operator) move a SPECIFIC bad reach closer?**
   Take the **5 concrete "far" reaches** from Q1. For each reach:
   - Test all swept `tensionScale` values and mesh densities on that exact reach: show **before (default) vs. best parameter error in metres** and whether the reach actually moves closer (`>= 15%` reduction) or stays stuck.
   - Measure the leak-free 1 km reach oracle (`summary_local_oracle.tsv`) to see whether spatially-varying tension (Mitášová & Mitáš 1993, DOI `10.1007/BF00893171`) is worth building, and whether observable chart features (`width`, `snd`, `bend`, `u`) predict the winning local `tensionScale`.
   - For reaches that stay stuck under every `tensionScale`, diagnose *why* (data void vs. isotropic bleed across a channel/headland vs. overshoot) and test a clean-room literature alternative in Python (`backlog/glm/tension_study/prototypes/`, e.g. contour-strike anisotropic weights per Merwade et al. 2006 DOI `10.1016/j.jhydrol.2006.06.018` with strike computed **strictly from visible `l1`/`l2` contours — zero target-contour leakage**, or $p$-Laplacian/AMLE per Almansa et al. 2002 DOI `10.1109/36.992791`) on at least 1–2 stuck reaches with before/after numbers and a zoom image.

---

## Execution Rules (Resumable + Bug-Fixing Autonomy)

1. **Bug-fixing autonomy (mandatory):** If you discover **any** bug along the way that affects the goal — data-preparation duplication, benchmark leakage, crashes, broken CLI flags, parser/summarizer errors — **fix it freely and directly in `src/`, `tools/`, or scripts (with a unit test and `ctest` green)** instead of working around it or reporting broken numbers. Document every fix in the report.
2. **Fresh, leak-free, resumable runs:** Clear or overwrite stale pre-fix logs in `backlog/glm/tension_study/runs/` (`FORCE=1` on the first clean pass, or delete `runs/` once before starting), then run via `backlog/glm/tension_study/run_tension_study.sh` so every cell is checkpointed to disk (`TIME wall=`) and resumable on interruption (`SKIP ... (done)`). Keep `ulimit -v 6000MB` and per-cell timeouts active.
3. **No git write operations** during an unattended idle run (`git commit`, `git push`, `git reset`, `git checkout`). Leave working tree clean and tested for review.
4. **No neuroslop:** Keep the final report (`backlog/glm/tension_study/REPORT.md`) concise and concrete — lead with the 5 close / 5 far reaches, exact numbers, before/after parameter movement on specific reaches, and visual crops. Every number must be verified against the leak-free TSVs.

---

## Definition of Done

- [ ] Clean leak-free sweep completed (0 failed cells) and checkpointed under `backlog/glm/tension_study/runs/` (gitignored).
- [ ] `summary_probe.tsv`, `summary_local_oracle.tsv`, `summary_crossband.tsv` regenerated from clean leak-free runs.
- [ ] `REPORT.md` replaced with a concise, verified report directly answering Q1 (5 close + 5 far reaches with zoom crops), Q2 (honest parameter sensitivity + Band-5 guard), and Q3 (concrete bad-reach movement before/after + next operator verdict).
- [ ] Any bugs discovered along the way are fixed in code with passing unit tests (`ctest` 100% green, `clang-format-18`, `cppcheck`, `lizard` clean).
