# Overnight Idle Task — Tensioned Surface Sensitivity, Failure Map & Local Reach Movability

## Goal

We now have a smooth, ODT-densified, tensioned biharmonic TIN surface (`src/interpolate/tension_surface.{h,cpp}`, Smith & Wessel 1990 + Bobenko–Springborn 2007 cotangent Laplacian + Chen–Xu 2004 ODT). It produces smoother contours (`turn_deg` reduced ~18–31%) and stays strictly bracketed (`bracket_viol == 0`), while leak-free hidden-isobath accuracy vs. `naive` varies substantially across charts (from −10% on `GR4APP12` to +8.6% on `GR3CFQQK`).

This overnight run investigates **four concrete scientific questions**:

1. **Q1 (Where close vs. where far):** Across 6 diverse ENC charts (`GR4APP12`, `US3EC08M`, `JP34NC8G`, `GR3CFQQK`, `NO3B1208`, `AU439145`), in which terrain situations does `tension_surface` land **close** to the hidden isobath, and where does it stay **far**? Stratify by strip width (`narrow` vs `wide`), proximity to interior `SOUNDG` (`snd_near` vs `snd_far`), contour curvature (`straight` vs `curved`), cross-strip position (`u_shallow`, `u_mid`, `u_deep`), and strip endpoints (`near_end` vs `interior`).
2. **Q2 (Global parameter sensitivity & Band-5 guard):** Which parameters of `TensionSurfaceParams` actually move the reconstructed isobath, and by how much?
   - `tensionScale ∈ {0.5, 1.0, 2.5, 5.0, 10.0}` (membrane-like → biharmonic plate)
   - `odtIters ∈ {0, 3}` (ODT mesh regularity ablation)
   - `densityFactor = 3.0, maxFreeNodes = 60000` (finer mesh check)
   - `pcgIters = 500` (solver convergence check)
   - `depareClamp ∈ {true, false}` (DEPARE bracket ablation)
   Verify on the 2-axis cross-band corpus that no setting trips the Band-5 `SOUNDG` over-depth guard.
3. **Q3 (Can changing parameters move a specific bad reach closer? — Spatially-Varying Tension Hypothesis, Mitášová & Mitáš 1993):**
   By joining per-sample probe outputs across `tensionScale ∈ {0.5, 1.0, 2.5, 5.0, 10.0}` on the exact same reference samples:
   - Measure the **1 km reach oracle** (best `tensionScale` per 1 km reach) vs. the best single global `tensionScale`.
   - Quantify what fraction of the worst 25% reaches (`p75+`) are **parameter-movable** (≥ 10% or ≥ 25% error reduction by changing `tensionScale`) vs. **parameter-invariant**.
   - Test whether observable chart features (`width`, `snd`, `bend`, `u`) distinguish reaches that prefer low tension (`s <= 1.0`, taut/membrane) from reaches that prefer high tension (`s >= 5.0`, stiff biharmonic).
4. **Q4 (Worst Surviving Reaches & Alternative Literature Paths):**
   Inspect the top-5 worst surviving bracketed reaches on `GR4APP12` and `US3EC08M` under default `tension_s2.5`. Classify each reach's root cause:
   - *(a) Tension-movable* (a different `tensionScale` fixes it → motivates spatially-varying tension, Mitášová & Mitáš 1993, DOI `10.1007/BF00893171`),
   - *(b) Directional / channel-strike mismatch* (isotropic operator bleeds across a channel or headland → motivates anisotropic cotangent weights along contour/channel strike, Merwade et al. 2006, DOI `10.1016/j.jhydrol.2006.06.018`),
   - *(c) Non-linear / overshoot / terracing* (motivates AMLE / $p$-Laplacian, Almansa et al. 2002, DOI `10.1109/36.992791`, or Sibson Natural Neighbor),
   - *(d) Fundamental data ambiguity* (wide strip with no interior `SOUNDG` and unseen shelf bend — irreducible without external data).
   If time remains after Phases 1–3, write a small **Python prototype** in `backlog/glm/tension_study/prototypes/` (never touching `src/`) testing one alternative operator (e.g. contour-strike anisotropic cotangent weights) on the worst surviving patch and record the measured delta in `REPORT.md`.

---

## Hard Rules

1. **No git write operations.** Do not run `git commit`, `git push`, `git checkout`, `git reset`, or `git stash`.
2. **Fix bugs that affect the goal freely.** If you discover any bug along the way that affects the validity of the study (e.g., data-preparation duplication, benchmark leakage, crashes, parser bugs), **fix it directly in `src/`, `tools/`, or scripts (and add/run a unit test)** instead of working around it or reporting invalid numbers, and document the fix clearly in `REPORT.md`. Keep exploratory scratch prototypes under `backlog/glm/tension_study/prototypes/`.
3. **Resumable, disk-first execution.** Every single run writes its output and `TIME wall=... rss=...` marker to `backlog/glm/tension_study/runs/`. Never delete `runs/`. After every phase, update `backlog/glm/tension_study/REPORT.md` immediately so an interruption at any moment preserves all completed measurements and interpretation.
4. **Memory & time caps on every run.** Always execute via `backlog/glm/tension_study/run_tension_study.sh` (which enforces `ulimit -v 6000MB` and `timeout 1800`). Never run uncapped binaries directly.
5. **English-only in repository files** (`REPORT.md`, scripts, comments).
6. **Skeptic posture.** Quote exact numbers from `summary_*.tsv`. Do not claim an improvement if only one chart moved or if Band-5 over-depth regressed.

---

## Execution Plan (Resumable Step-by-Step)

### Step 0 — Verify build & resume state
```bash
ls -l build_rel/crossband_bench build_rel/naive_worst_probe
```
If either binary is missing, build it:
```bash
cmake --build build_rel --target crossband_bench naive_worst_probe -j4
```

### Step 1 — Phase 1: Baseline vs. Default Tension (6 charts, ~3–5 min)
```bash
PHASES="1" JOBS=2 bash backlog/glm/tension_study/run_tension_study.sh
```
After Phase 1 finishes:
- Inspect `backlog/glm/tension_study/summary_probe.tsv` and Table 1 in `REPORT.md`.
- Write your **Q1** analysis into `REPORT.md` immediately (which strata are close vs. far, where `tension` beats `naive` most/least).

### Step 2 — Phase 2: Tension Spectrum & Ablation Probes (4 core charts, ~15–25 min)
```bash
PHASES="2" JOBS=2 bash backlog/glm/tension_study/run_tension_study.sh
```
After Phase 2 finishes:
- Inspect `summary_probe.tsv` and `summary_local_oracle.tsv` (Tables 1 & 2 in `REPORT.md`).
- Write your **Q2 (probe sensitivity)** and **Q3 (local reach movability & spatially-varying tension)** analyses into `REPORT.md` immediately.

### Step 3 — Phase 3: Cross-Band 2-Axis Sweep (6 coarse→Band-5 pairs, ~25–40 min)
```bash
PHASES="3" JOBS=2 bash backlog/glm/tension_study/run_tension_study.sh
```
After Phase 3 finishes:
- Inspect `summary_crossband.tsv` (Table 3 in `REPORT.md`).
- Complete **Q2 (Band-5 depth guard check)** in `REPORT.md`.

### Step 4 — Q4: Top-5 Worst Surviving Reaches Diagnostic
Write a short read-only analysis script `backlog/glm/tension_study/prototypes/inspect_worst_reaches.py` that reads `runs/probe/GR4APP12.tension_s*.txt` and `runs/probe/US3EC08M.tension_s*.txt`, lists the top-5 worst 1 km reaches under `tension_s2.5` with:
- `(x, y)` centroid, `refcomp`, `width`, `snd`, `bend`, `u`, `end`
- Error under `naive` and under each `tensionScale ∈ {0.5, 1.0, 2.5, 5.0, 10.0}`
- Classification into *(a) tension-movable*, *(b) directional/channel-strike*, *(c) non-linear/clamp*, or *(d) data-ambiguous*.

Record the table and classification in `REPORT.md` under **Q4**.

### Step 5 — Optional Q5: Alternative Methodological Prototype (only if Steps 1–4 are complete)
If Q4 shows significant **parameter-invariant** reaches driven by channel/contour anisotropy (not tension scale), write a self-contained Python prototype in `backlog/glm/tension_study/prototypes/aniso_cotan_probe.py` (using `numpy` + `matplotlib.tri`, no `scipy`) on one worst reach patch, comparing isotropic `tension_s2.5` vs. contour-strike anisotropic weights (Merwade et al. 2006), and record the exact before/after numbers in `REPORT.md` under **Q5**.

---

## Resume Instructions (if interrupted)

Simply re-run the same command:
```bash
PHASES="1 2 3" JOBS=2 bash backlog/glm/tension_study/run_tension_study.sh
```
Every completed cell prints `SKIP ... (done)` and is untouched. To retry a previously failed cell, pass `FORCE=1` with `ONLY=<CHART_OR_PAIR>`.
