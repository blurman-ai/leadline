# LEDGER — #201 Inverse reachability of the BRIEF §1.1 model on two frozen sites

> **All results in this ledger are labelled "with answer" (BRIEF §7, AGENTS.md §5).**
> The hidden charted isobath is visible while scoring and exploring controls to learn what the
> §1.1 surface model can reach. None of these numbers are promotion evidence or product claims.

Goal (from `backlog/new/201_inverse_reachability_frozen_sites.md`):
Find which settings of the BRIEF §1.1 controls (insertion placement/density, slope targets at
original contour vertices, relaxation parameters including #200 in-loop local relaxation) reproduce
the hidden isobath on two frozen sites, with shape and position scored together (worst place first).

## Frozen sites, inputs, and measurer

- **Measurer:** `crossband_bench` (#198 fixed reference-derived reach & `ref_sample_hash`) +
  `iso_quality --chart <cell> --holdout <L>` (#198 order-invariant turning angles + #199 derived
  source-break `IsoBreakField` / `IsoStrip` excuse gate), built from `master` @ `ace3861` +
  `tools/iso_quality.cpp` plot-mode `--chart` wiring.
- **Inputs** (`/home/localadm/projects/leadline/data-local/crossband_typed_194/`):
  - `JP44MONC.chart` (`sha256 88beaccd...`), truth `JP54MONC.chart` (`ef0aa010...`).
  - `GR4APP12.chart` (`sha256 ea358a0f...`, byte-identical to `inverse195_inputs/GR4APP12.chart`),
    truth `GR5V6K03.chart` (`ea67f875...`).
- **Site 1 — JP44MONC, hidden 10 m (brackets 5 / 20 m):**
  - Focus: around charted sounding `(11136.15, 11839.27)` (`z = 10.00 m`).
  - Frozen plot crop (8 × 8 km): `[7136.15, 7839.27, 15136.15, 15839.27]` (`--plot-center 11136.15 11839.27`).
  - Frozen local positional window (4 × 4 km around sounding): `[9136.15, 9839.27, 13136.15, 13839.27]` (`n_ref = 291`, `--sample-step 25`).
  - Whole-chart frozen reference sample: `ref_sample_n = 5930`, `ref_sample_hash = 728a922beb8e30dd`, `reach_m = 13991.2`.
  - Local source context: four pinned `z = 10.00 m` soundings at `(11136.15, 11839.27)`, `(10095.34, 12285.78)`, `(10025.19, 11326.57)`, `(11082.16, 13218.73)` flanked by `8.9–9.8 m` to the NW and `10.2–13.7 m` to the E/S.
- **Site 2 — GR4APP12, hidden 100 m (brackets 50 / 200 m):**
  - Focus: the bend of `gates/195_inverse_shape.png` (spike at `(29874, 37204)` m).
  - Frozen plot crop & positional window (8 × 8 km): `[26807.44, 32365.42, 34807.44, 40365.42]` (`--plot-center 30807.4357 36365.4212`, `n_ref = 2312`, `--sample-step 25`).
  - Whole-chart frozen reference sample: `ref_sample_n = 10873`, `ref_sample_hash = 588d4595e7573a40`, `reach_m = 3251.0`.
  - Local source context: soundings `127, 135, 168 m` on the deep side and `50 m` contour + `16, 17, 72 m` soundings on the shallow side.

- **Reachability operational bar (shape + position together, worst place first, "with answer"):**
  1. **Smoothness gate (#198 + #199):** `unexc50 == 0` AND `gate = PASS` on the frozen crop — no unexcused break > 50° at 10 m resample outside the derived near of a bracketing-rung break. (Note: `iso_quality` itself passes when `unexc50 <= ref + 2`, `maxUnexc10 <= max(60°, ref + 15°)`, `maxTurn3`, `wiggleRatio`, and `maxStickTurn` all pass; we report both `unexc50` and `gate`.)
  2. **Position (worst place first):** substantial reduction of the site's worst and p95 `ref→rec` and `rec→ref` deviations relative to naive (target: no missing branch / >500 m hole on JP44MONC; clear bend recovery without >500 m spike/offset on GR4APP12), verified visually in the gallery.

- **Budget:** one agent-day, started 2026-12-14 15:46 MSK.

---

## Baseline observation (with answer, 2026-12-14 15:50 MSK)

Commands: `crossband_bench --holdout <10|100> --sample-step 25 --densify-max-depth 0 --plot-center <cx cy>` + `iso_quality --chart <cell> --holdout <L>` (raw: `data-local/inverse201/base/`).

### Site 1 — JP44MONC, hidden 10 m (`ref_sample_n=5930, hash=728a922beb8e30dd`, local 4×4 km `n_ref=291`)

| Variant | Crop segs | `spikes50` | `unexc50` | `maxUnexc10` | `gate` | Local `ref→rec` mean / p95 / max (m) | Local `rec→ref` mean / p95 / max (m) | Notes |
|---|---:|---:|---:|---:|---|---|---|---|
| `REF` | 249 | 0 | 0 | 0.00° | REF | — | — | `maxTurn10=34.33°` |
| `naive` | 17 | 3 | 3 | 180.00° | FAIL | 492.8 / 1126.9 / **1181.3** | 394.8 / 751.5 / 813.6 | 10 m branch missing near `(11240, 11741)` |
| `canonical` (global, b=4096) | 17 | 3 | 3 | 180.00° | FAIL | 492.8 / 1126.9 / **1181.3** | 394.8 / 751.5 / 813.6 | Byte-identical crop (`cf995572378e0a76`): 0 insertions in site |
| `canonical --sched-local-relax` (b=4096) | 17 | 3 | 3 | 180.00° | FAIL | 492.8 / 1126.9 / **1181.3** | 394.8 / 751.5 / 813.6 | Byte-identical crop (`cf995572378e0a76`): 0 insertions in site |
| `tension` (dense, pcg=250) | 58 | 5 | 5 | 120.48° | FAIL | 286.1 / 573.6 / **600.6** | 330.6 / 642.5 / 703.3 | Worst break `120.48°` at `(11133.4, 11840.7)` — 3 m from pinned `z=10.0` sounding |

### Site 2 — GR4APP12, hidden 100 m (`ref_sample_n=10873, hash=588d4595e7573a40`, crop 8×8 km `n_ref=2312`)

| Variant | Crop segs | `spikes50` | `unexc50` | `maxUnexc10` | `gate` | Crop `ref→rec` mean / p95 / max (m) | Crop `rec→ref` mean / p95 / max (m) | Notes |
|---|---:|---:|---:|---:|---|---|---|---|
| `REF` | 796 | 0 | 0 | 0.00° | REF | — | — | `maxTurn10=49.06°` |
| `naive` | 245 | 23 | 13 | 132.04° | FAIL | 164.9 / 519.4 / **965.0** | 171.6 / 559.1 / 850.3 | Worst turns at `(30830, 36429)` 143°, `(30776, 36279)` 141° |
| `canonical` (global, b=4096) | 248 | 26 | 11 | 133.79° | FAIL | 158.6 / 519.4 / **965.0** | 164.7 / 559.1 / 850.3 | Almost untouched in bend |
| `canonical --sched-local-relax` (b=4096) | 246 | 25 | 12 | 132.91° | FAIL | 170.3 / 585.8 / **965.0** | 194.8 / 648.0 / 875.6 | Slightly worse than naive at default budget |
| `tension` (dense, pcg=250) | 605 | 0 | 0 | 0.00° | **PASS** | 118.3 / 329.8 / **512.4** | 97.7 / 274.9 / 386.2 | Smooth PASS; PCG=250 may be unconverged (check PCG=5000 per DECISIONS 2026-12-13) |

### Key architectural observation before hypotheses
Inspecting `src/interpolate/local_relax.cpp` vs `src/interpolate/tension_surface.cpp`:
- In `--variant canonical --sched-local-relax` (#200), the in-loop local relaxer is a **pure inverse-distance harmonic Laplacian** inside `localRelaxRadiusM` with `localRelaxSweeps` Jacobi sweeps and bracket clamping. It **does not** read the contour-vertex slope-target controls (`fcNormalWeight`, `navierContours`, `contourKinkHinges`, `anisoGain`, `planCurvGain`, `depthPower`, `tensionScale`).
- Those slope-target and biharmonic-elastic controls live in `tension_surface.cpp` (used by `--variant canonical` without `--sched-local-relax` and by `--variant tension`).
- Therefore we test **both** paths: (A) the #200 in-loop local-relaxation path (placement/density + local relaxation radius/sweeps), and (B) the global tensioned-elastic path on both the scheduler mesh (`canonical`) and dense mesh (`tension`) (placement/density + contour slope targets + tension scale + converged PCG).

---

## H1 (Site 1 — JP44MONC 10 m): Budget & placement starvation vs. pinned-sounding kink

- **Question:** Why is the 10 m branch missing in `canonical` around `(11136.15, 11839.27)`, and can increasing insertion density (`--sched-budget`, `--sched-width`, `--sched-spacing-width`, `--no-sched-profile`, `--sched-profile-warp`) under `--sched-local-relax` or global `canonical` recover the 10 m branch smoothly?
- **Rivals:**
  - **H1a (placement starvation only):** Raising budget (16384–65536) and tightening `--sched-width` / `--sched-spacing-width` puts nodes into the `(11136, 11839)` neighbourhood, closing the 1181 m gap and eliminating the 180° foldback; local relaxation (#200) or global tension then settles a smooth 10 m contour (`unexc50 == 0`).
  - **H1b (pinned-sounding structural barrier):** Even when dense nodes are inserted around `(11136.15, 11839.27)`, the four pinned `z = 10.00 m` soundings sit directly on the target level and act as point Dirichlet constraints (logarithmic/conical singularities of the 2D harmonic/biharmonic elastic). Consequently the 10 m contour is forced to pass through `(11136.15, 11839.27)` with a sharp turn (> 50°, unexcused because no 5 m or 20 m source break is nearby), OR the surrounding soundings (`10.2, 11.2, 11.7` vs `8.9, 9.6, 9.8`) force a positional/smoothness trade-off that harmonic local relaxation cannot resolve.
  - **H1c (measurer/sample artifact):** The 180° turn or 1181 m error comes from a crop boundary or broken stitching rather than the surface itself.
- **Predictions (written 2026-12-14 15:54 MSK, before the run):**
  - **H1a →** At budget 32768 + `--sched-width 0.025 --sched-spacing-width 0.02`, JP44MONC crop segs rise from 17 to > 60, local `ref→rec` max drops from 1181 m to < 350 m, and `unexc50` drops to 0.
  - **H1b →** Increasing density lowers `ref→rec` max from 1181 m to ~400–650 m, but either (i) `unexc50` stays > 0 with a worst turn pinned within ~20 m of `(11136.15, 11839.27)` (or another `z=10.0` sounding), or (ii) local harmonic relaxation pulls the 10 m line away from the hidden 10 m contour where `z=10.0` soundings sit in a wide 5–20 m strip.
  - **H1c →** Checking the actual coordinates of the 180° turn and 1181 m error shows them sitting on the crop edge `[7136, 15136] × [7839, 15839]`.
- **Test:** Sweep placement/density on JP44MONC (`canonical` global with `--tension-pcg 5000` AND `canonical --sched-local-relax` with `radius=250/500/1000, sweeps=4/16/64`, plus `tension --tension-pcg 5000` with `densityFactor` 1–4 and `tensionScale` 0.5–10). Decision rule: check whether any run reaches `unexc50 == 0` AND local `ref→rec` max < 400 m; inspect coordinates of worst turn and worst positional error.
- **Промер:** `crossband_bench` + `iso_quality --chart JP44MONC.chart --holdout 10` → raw: `data-local/inverse201/jp44_h1/`.
- **Result (with answer, 2026-12-14 15:58 MSK, 15 runs, frozen `ref_sample_hash=728a922beb8e30dd`):**
  - `canonical` global (`budget=16384..32768`) with `--sched-profile` ON (`c_g_b16_def`, `c_g_b32_fine`, `c_g_b32_warp`) and ALL `--sched-local-relax` runs with `--sched-profile` ON (`r250/s4` through `r2000/s64`): **0 insertions reached the site** (`segs=17`, `unexc50=3`, `maxUnexc10=180.0°`, local `ref→rec` mean/p95/max = `492.8 / 1126.9 / 1181.3 m`, identical to `naive`). Reason: the Dean strip-profile `benefitM > 0` class elsewhere on JP44MONC consumes the entire 32 768 budget before zero-benefit faces around `(11136, 11839)` are ever popped.
  - Turning `--no-sched-profile` ON (`c_g_b32_noprof`): insertions reach the site (`segs=29`), cutting local `ref→rec` mean/p95/max from `492.8/1126.9/1181.3 m` → **`247.9/581.5/611.4 m`**, but smoothness still fails (`unexc50=4`, `maxUnexc10=180.0°` at `(10095.3, 12285.8)` — exact coordinate of pinned `z=10.00 m` sounding; note PCG did not reach `1e-6`, `rN/b = 4.8e-3`). With `--sched-local-relax` (`r1000/s32`, `--no-sched-profile`): `segs=28`, `unexc50=6`, `maxUnexc10=180.0°`, local `ref→rec` `415.0/776.3/796.3 m` (worse than global solve).
  - Dense `tension` (converged `pcg=5000`, `rN/b <= 1.9e-9`):
    - `t_def_p5000` (38 099 free): `segs=58, unexc50=5, maxUnexc10=115.92°` at `(11133.1, 11840.8)` (`segPrev=374 m, segNext=334 m`), local `ref→rec` `286.1/573.6/600.8 m`.
    - `t_ts10_p5000` (`tensionScale=10`): `segs=70, unexc50=3, maxUnexc10=102.41°` at `(10138.0, 14781.9)` — **the spike at `(11136, 11839)` disappeared from the top-10 worst turns**, local `ref→rec` `283.6/589.9/618.4 m`, `recMax` dropped `703.5 → 623.9 m`.
    - `t_d2_p5000` (`density=2.0`, 54 073 free): still `segPrev=364 m` around `(11134.7, 11840.5)` (`171.48°`) because `maxSpacingM = 350 m` caps resolution in the wide 5–20 m strip!
    - `t_nofc_p5000` and `t_nonav_p5000`: identical to `t_def_p5000` in this site (`rN=9.99e-10` on `t_nofc`; note side finding: `rN/b=9.99e+290` due to `||b||≈0` when `fcNormalWeight=0`).
- **Verdict:** **H1a refuted** (budget/spacing alone with profile ON never reaches the site, and even dense `tension` with default `maxSpacingM=350 m` fails smoothness); **H1c refuted** (worst turns sit at interior pinned `z=10.0` soundings `(11136, 11839)` and `(10095, 12286)`, not crop edges); **H1b partially survives** and spawns **H3** (test whether lowering `maxSpacingM` below 350 m + higher `tensionScale` removes the 350 m stick-turns around the pinned `z=10.0` soundings).
- **Spawned:** H3.

---

## H3 (Site 1 — JP44MONC 10 m): Removing the `maxSpacingM=350 m` resolution cap + elastic/slope tuning

- **Question:** In H1, `t_def_p5000` and `t_d2_p5000` still had 334–374 m segments directly incident on the pinned `z=10.0` soundings because `TensionSurfaceParams::maxSpacingM = 350 m`. If we lower `maxSpacingM` to 100 m / 60 m (raising `maxFreeNodes` to 150 000) and sweep `tensionScale` (`2.5, 5, 10, 20`) and slope/anisotropy controls (`anisoGain`, `planCurvGain`, `depthPower`), can the model reach `unexc50 == 0` AND close the positional gap on JP44MONC?
- **Rivals:**
  - **H3a (resolution cap was the blocker):** At `maxSpacingM = 100 m` (or `60 m`) + `tensionScale = 5..10`, segments near `(11136, 11839)` shorten from ~350 m to ~60–100 m, `unexc50` drops to 0 (`gate = PASS`), and local `ref→rec` max drops below 400 m.
  - **H3b (smoothness reachable, position structurally bounded):** Lowering `maxSpacingM` + raising `tensionScale` reaches `unexc50 == 0` (`gate = PASS`), proving smooth contours are reachable even through pinned `z=10.0` soundings, **but** local `ref→rec` max stays ~500–650 m because the hidden 10 m contour traverses a 3–5 km wide flat shelf between 5 m and 20 m where no source contour constrains its exact path.
  - **H3c (pinned `z=10.0` sounding forces an unexcused kink even at 60 m spacing):** Even at `maxSpacingM = 60 m`, the 2D biharmonic/harmonic singularity at pinned `z=10.0` keeps `unexc50 > 0` at `(11136, 11839)`.
- **Predictions (written 2026-12-14 16:02 MSK, before the run):**
  - **H3a →** At `maxSpacingM = 100 m` + `tensionScale = 10`, `unexc50 == 0`, `gate = PASS`, and local `ref→rec` max < 400 m.
  - **H3b →** At `maxSpacingM = 100 m` + `tensionScale = 10`, `unexc50 == 0`, `gate = PASS`, while local `ref→rec` max remains 500–650 m (worst point far from the pinned soundings, in the unmeasured gap between `(10025, 11327)` and `(10799, 10997)` or NW shelf).
  - **H3c →** Even at `maxSpacingM = 60 m`, `unexc50 >= 1` with worst turn > 50° within 50 m of a pinned `z=10.0` sounding.
- **Test:** Converged `LL_DIAG=1` runs on JP44MONC (`--tension-pcg 5000`) varying `maxSpacingM ∈ {150, 100, 60}`, `tensionScale ∈ {2.5, 5, 10, 20}`, plus `anisoGain ∈ {0, 1, 3}`, `planCurvGain ∈ {-0.5, 0, 0.5}`, `depthPower ∈ {0.7, 1.0, 1.5}`, and `canonical` global at `budget=65536 --sched-width 0.01 --sched-spacing-width 0.01 --no-sched-profile`.
- **Промер:** `crossband_bench` (`LL_DIAG=1`) + `iso_quality --chart JP44MONC.chart --holdout 10` → raw: `data-local/inverse201/jp44_h3/`.
- **Result (with answer, 2026-12-14 16:08 MSK, 17 runs, frozen `ref_sample_hash=728a922beb8e30dd`):**
  - Lowering `maxSpacingM` (`350 → 150 → 100 → 60 m`) + raising `tensionScale` (`2.5 → 5 → 10 → 20`) eliminates the spike at the site sounding `(11136.15, 11839.27)` completely (`< 40°`) and cuts `unexc50` from `8` (at `ms=100, ts=2.5`) → `4` (`ts=5`) → **`1`** (`ts=10..20`, `maxUnexc10 = 79.8° → 65.0° → 58.9°` at `ms=60, ts=10`).
  - With `depthPower = 1.5` (`t_ms100_ts10_p15`, 144 068 free, `rN/b = 6.6e-11`): `unexc50 = 1 (57.52°)` passes the `#198+#199` scalar gate (`gate = PASS` because `unexc50 <= ref + 2` and `maxUnexc10 < 60°`), local `ref→rec` `290.6 / 593.9 / 610.5 m`. **No Site 1 run met the stricter `unexc50 == 0` bar.**
  - **Visual critique (`gates/201/jp44_reachability.png`) catches two structural failures that scalar metrics alone hide:**
    1. *Fake islands around pinned `z=10.00 m` soundings:* at `tensionScale >= 10`, biharmonic overshoot creates two closed 10 m loops around the neighbouring pinned `z=10.00 m` soundings `(10095, 12286)` and `(9820, 14060)–(10136, 14780)` — that loop is where the remaining `57.5°–79.8°` turn sits and why `recMax` rises from `647 m` (`ts=2.5`) to `877–910 m` (`ts=10..20`).
    2. *Unreachable positional floor (~600 m) at `(9753.6, 10374.2)`:* the source chart's nearest 5 m contour is **6 192 m** away and nearest 20 m contour is **8 909 m** away (a ~15 km flat shelf). The charted 10 m contour (`REF`) runs ~500 m east of the pinned `z=10.00 m` sounding `(9022.6, 10067.2)` (cartographic shoal-bias generalisation). Any chart-preserving surface (`BRIEF §1`, originals pinned) MUST pass `z=10.00` through `(9022.6, 10067.2)`, so `refMax ≈ 596–614 m` is structurally unreachable by any §1.1 control.
  - **One-factor sensitivity around `t_ms100_ts10` (`unexc50=1, maxUnexc10=79.84°, ref_m=290.4, refMax=610.8, recMax=877.0`):**
    - `maxSpacingM × tensionScale` (**coupled interaction — neither alone suffices**):
      - holding `tensionScale = 10` fixed: `350 m → 3 spikes (102.4°)`, `100 m → 1 (79.8°)`, `60 m → 1 (58.9°)` (`refMax` flat `611–618 m`);
      - holding `tensionScale = 2.5` fixed: lowering `maxSpacingM` *worsens* spikes: `350 m → 5 (115.9°)`, `150 m → 6 (113.2°)`, `100 m → 8 (158.0°)`;
      - holding `maxSpacingM = 100 m` fixed: `ts=2.5 → 8 (158°), recMax=647`, `ts=5 → 4 (89°), recMax=802`, `ts=10 → 1 (79.8°), recMax=877`, `ts=20 → 1 (65.0°), recMax=899` — **smoothness vs fake-island trade-off**.
    - `depthPower`: `0.7 → 85.5°`, `1.0 → 79.8°`, `1.5 → 57.5° (PASS)` — **active interior lever**.
    - `anisoGain` (`0, 1, 3`), `planCurvGain` (`-0.5, 0, +0.5`), `fcNormalWeight` (`0, 4, 16`), `navierContours` (`on, off`): **0.0 m positional effect and < 0.02° turn effect** — contour-vertex boundary controls decay completely 6–9 km away from the 5 m and 20 m contours.
    - `canonical` global (`budget=65536, width=0.01, spacing=0.01, --no-sched-profile, ts=10`): `segs=77, unexc50=5 (110.1°), refMax=619.2 m` (unconverged PCG `rN/b = 2.1e-3`; scheduler still places far fewer nodes in this flat shelf than `tension` at `maxSpacing=100 m`).
- **Verdict (Site 1 — JP44MONC 10 m): PARTIALLY REACHED (NOT cleanly reached).** Smoothness *at* `(11136.15, 11839.27)` is reached (`< 40°`, and `t_ms100_ts10_p15` passes the scalar `#198+#199` gate), **but** visual inspection shows biharmonic fake islands around neighbouring `z=10.00 m` soundings at `ts >= 10`, and the ~600 m positional error at `(9753.6, 10374.2)` is structurally unreachable under exact sounding pinning on a 15 km contourless shelf. **H3b survives** (with the fake-island caveat).

---

## H2 (Site 2 — GR4APP12 100 m): Can #200 local relaxation reach the smooth bend that dense `tension` reached, and is dense `tension` converged?

- **Question:** In the baseline, `tension` (pcg=250) already passed smoothness (`unexc50=0, maxTurn10=43.1°`) and cut crop `ref→rec` max from `965 m → 512 m`, while `canonical --sched-local-relax` (budget 4096) failed (`unexc50=12, max=965 m`). Can `--sched-local-relax` reach the same or better shape+position when given sufficient placement/density and relaxation length/sweeps, and what happens to `tension` at converged PCG (5000)?
- **Rivals:**
  - **H2a (local relaxation reaches with density + radius/sweeps):** With higher budget (`16384–65536`), finer `--sched-width`/`--sched-spacing-width`, and tuned `localRelaxRadiusM` (250–2000 m) / `localRelaxSweeps` (4–64), `--sched-local-relax` achieves `unexc50 == 0` and crop `ref→rec` max ≤ 512 m.
  - **H2b (harmonic local relaxation smooths corners only partially / lags biharmonic slope-targets):** Because #200 `LocalRelaxer` is a 1-ring harmonic Laplacian without contour slope targets (`fcNormalWeight`/`navierContours`/`tensionScale`), raising density + local relaxation eliminates the 130° triangulation spike at `(29874, 37204)` (dropping `maxUnexc10` below 50° or close to it), but cannot match the positional bend recovery of slope-aware biharmonic relaxation (`tension` / global `canonical`), OR needs very large radius/sweeps to propagate across the 3.7 km strip.
  - **H2c (`tension` PASS at pcg=250 is a solver transient, per DECISIONS 2026-12-13):** At `pcg=5000` (`LL_DIAG=1` true residual < 1e-6), `tension` regresses in shape or position.
- **Predictions (written 2026-12-14 15:54 MSK, before the run):**
  - **H2a →** `--sched-local-relax` at `budget=32768, width=0.025, spacing=0.02, radius=1000, sweeps=32` reaches `unexc50 == 0` and crop `ref→rec` max ≤ 512 m.
  - **H2b →** `--sched-local-relax` at `budget=32768, width=0.025, spacing=0.02` cuts `maxUnexc10` sharply from 133° toward 50–70°, while `canonical` (global tension, converged `pcg=5000`) or `tension` (converged `pcg=5000`) achieves strictly better combined smoothness (`unexc50 == 0`) and position (`ref→rec` mean < 120 m, max < 500 m).
  - **H2c →** Raising `tension` from `pcg=250` to `pcg=5000` breaks `PASS` (`unexc50 > 0`) or worsens `ref→rec` max by > 50 m.
- **Test:** Run converged `LL_DIAG=1` sweeps on GR4APP12: (1) `tension` at `pcg=250, 2500, 5000`, (2) `canonical` global at `budget=32768, width=0.025, spacing=0.02, --no-sched-profile, pcg=5000` (reproducing #195's `tiplocal32` on the current tree + #199 measurer), (3) `canonical --sched-local-relax` at `budget=32768, width=0.025, spacing=0.02, --no-sched-profile` across `radius={250, 500, 1000, 2000}` and `sweeps={4, 16, 64}`.
- **Промер:** `crossband_bench` (`LL_DIAG=1`) + `iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42` → raw: `data-local/inverse201/gr4_h2/`.
- **Result (with answer, 2026-12-14 15:59 MSK, 10 runs, frozen `ref_sample_hash=588d4595e7573a40`):**
  - **Dense `tension` convergence:** `t_p2500` and `t_p5000` are identical (`rN/b = 7.43e-12`, 36 031 free): `unexc50=0, spikes50=0, maxTurn10=48.32°` → **`gate = PASS`**, crop `ref→rec` mean/p95/max = `118.3 / 329.8 / 513.9 m`, `rec→ref` p95/max = `273.6 / 381.8 m`.
  - **Global `canonical` with `#195` fine placement (`c_g_tip32`, `--no-sched-profile`, `pcg=5000`, `rN/b = 1.26e-8`):** `unexc50 = 0` (`spikes50 = 1` at `(31051, 38342)` = 66.6°, excused by #199!), `gate = FAIL(maxTurn3, maxStickTurn)` due to remaining ~130–147 m segments; **position beats `t_p5000` substantially**: crop `ref→rec` `105.2 / 287.0 / 400.8 m`, `rec→ref` p95/max = `205.9 / 335.1 m`! Keeping `--sched-profile` ON (`c_g_tip32_prof`) starves the bend (`segs=271, unexc50=9, refMax=964.9 m`).
  - **#200 `--sched-local-relax` with the exact same fine placement (`c_lr_tip32_r250_s4` .. `r2000_s64`):** inserts the same density (`segs=442`), **but severely regresses below naive**: `unexc50 = 12–18`, `maxUnexc10 = 102.7°–152.7°`, crop `ref→rec` `249.8–253.0 / 683.9–696.8 / 1021.3–1025.1 m` (vs naive `164.9 / 519.4 / 965.0 m`). Increasing radius `250 → 2000 m` and sweeps `4 → 64` barely moves `refMax` (`1025 → 1021 m`) and *worsens* `maxUnexc10` (`102.7° → 152.7°`).
- **Verdict:** **H2c refuted** (dense `tension` PASS is fully converged at `rN/b = 7.4e-12`); **H2a refuted** (#200 harmonic `1/d` local relaxation fails both smoothness and position even with 32 768 budget, `r=2000 m`, `s=64`); **H2b survives** (slope-aware tensioned elastic reaches the bend; #200 `1/d` local relaxation actively shifts the contour away from truth).
- **Spawned:** H4 (one-factor sensitivity of all §1.1 controls around the reaching GR4APP12 settings + 1D cross-section trace explaining why #200 `1/d` local relaxation fails).

---

## H4 (Site 2 — GR4APP12 100 m): Simplest reaching setting, one-factor sensitivity, and trace of #200 local-relax failure

- **Question:** (1) What is the simplest setting that passes BOTH smoothness (`gate = PASS`, `unexc50 == 0`) AND strong position (`refMax <= 450 m`) on GR4APP12, and what is the one-factor sensitivity of every §1.1 control around it (placement/density, slope targets `fcNormalWeight`, `navierContours`, `contourKinkHinges`, `anisoGain`, `planCurvGain`, `depthPower`, `tensionScale`)? (2) Why does #200 `LocalRelaxer` shift the 100 m contour by ~1020 m on the same 32 768-node topology where global tension gets 400.8 m?
- **Rivals:**
  - **H4a (simplest reaching setting = `tension` with tuned `tensionScale` / slope targets, or `c_g_tip32` with higher budget):** One-factor sweep around `t_p5000` (varying `tensionScale`, `fcNormalWeight`, `navierContours`, `contourKinkHinges`, `anisoGain`, `planCurvGain`, `depthPower`, `maxSpacingM`) keeps `gate = PASS` and drops `refMax` below 450 m; OR raising `c_g_tip32` budget to 65536 clears `maxTurn3/maxStickTurn` to `PASS` at `refMax <= 400 m`.
  - **H4b (why #200 `LocalRelaxer` regressed — `1/d` non-linear-precision pull toward dense 50 m contour):** A 1D section cut `(29790, 37209) → (31600, 37209)` across the bend shows `c_lr_tip32` depths systematically biased shallow (pulled toward the densely digitized 50 m contour vertices by `1/d` weights) or stuck near P1+bracket clamps, pushing the 100 m crossing hundreds of metres off the true bend, while `c_g_tip32` and `t_p5000` follow the smooth slope between 50 m and the 127/135/168 m soundings.
- **Predictions (written 2026-12-14 16:04 MSK, before the run):**
  - **H4a →** Around `t_p5000`, `tensionScale` and `depthPower`/`anisoGain` are the dominant levers (changing `refMax` by > 50 m), while `navierContours` / `fcNormalWeight` change the bend curvature near the 50 m contour; at least one clean setting achieves `gate = PASS` (`unexc50 == 0`) AND `refMax <= 450 m`.
  - **H4b →** On the 1D section across the bend, `c_lr_tip32_r1000_s32` shows systematically shallower depth (by 15–40 m) than `t_p5000` / `c_g_tip32` in the interior of the 50–200 m strip, plus jagged piecewise jumps at triangles where `1/d` weights switch from 50 m contour vertices to sparse deep soundings.
- **Test:** (1) One-factor sweep around `t_p5000` (`pcg=5000`) on GR4APP12 (`tensionScale ∈ {0.5, 1.0, 2.5, 5.0, 10.0}`, `fcNormalWeight ∈ {0, 4, 16}`, `navierContours ∈ {on, off}`, `contourKinkHinges ∈ {off, on}`, `anisoGain ∈ {0, 1, 3}`, `planCurvGain ∈ {-0.5, 0, 0.5}`, `depthPower ∈ {0.8, 1.0, 1.5}` with `--no-tension-adaptive-power`, `maxSpacingM ∈ {150, 350, 700}`, plus `c_g_tip64` at `budget=65536`). (2) 1D `--holdout-section 29500 37209 31800 37209` comparing `naive`, `c_g_tip32`, `c_lr_tip32_r1000_s32`, and `t_p5000`.
- **Промер:** `crossband_bench` (`LL_DIAG=1`) + `iso_quality --chart GR4APP12.chart --holdout 100 --bbox 26807.44,32365.42,34807.44,40365.42` → raw: `data-local/inverse201/gr4_h4/`.
- **Result (with answer, 2026-12-14 16:08 MSK, 21 runs + 4 1D sections, frozen `ref_sample_hash=588d4595e7573a40`):**
  - **Simplest reaching setting:** default `tension` (`t_base`, `--tension-pcg 5000`, `rN/b = 7.4e-12`, 36 031 free, 4.3 s): `unexc50=0, spikes50=0, maxTurn10=48.32°` (**PASS**), crop `ref→rec` mean/p95/max = `118.3 / 329.8 / 513.9 m`, `rec→ref` p95/max = `273.6 / 381.8 m`.
  - **Best one-control improvement (`t_an3`, `--tension-aniso 3.0`):** `unexc50=0, maxTurn10=41.45°` (**PASS**), crop `ref→rec` = `109.2 / 295.6 / 388.4 m`, `rec→ref` = `241.0 / 324.4 m`.
  - **Best clean pair (`t_hinge_an3`, `--tension-contour-kink-hinges --tension-aniso 3.0`):** `unexc50=0, maxTurn10=43.23°` (**PASS**), crop `ref→rec` = **`104.9 / 279.0 / 355.7 m`** (−63% worst error vs naive `965.0 m`), `rec→ref` = **`221.1 / 324.5 m`** (−62% vs naive `850.3 m`). Visually clean on `gates/201/gr4_reachability.png` (no fake islands, no spike at `(29874, 37204)`).
  - **One-factor sensitivity around `t_base` (`unexc50=0, maxT10=48.32°, ref_m=118.3, refMax=513.9, recMax=381.8`):**
    - `tensionScale` (**strongest, narrow window around 2.5**): `0.5 → FAIL (unexc50=3, refMax=1020.6)`, `1.0 → FAIL (unexc50=2, refMax=838.6)`, `2.5 → PASS (0, 513.9)`, `5.0 → FAIL (3, 157.2°, recMax=1149.7 overshoot loop at (32978,34867))`, `10.0 → FAIL (1, 89.0°, recMax=1207.7)`.
    - `navierContours` (**huge positional lever, trades 1 small kink**): `on → 118.3 / 513.9 (unexc50=0, PASS)`, `off → 90.3 / 293.6 (unexc50=1, 52.5°, PASS)`; combining `off + aniso=3` breaks smoothness (`81.96° FAIL` at `(27010, 35328)`).
    - `anisoGain` (**clean win on both axes**): `0 → 124.3 / 578.1 (49.4° PASS)`, `1 → 118.3 / 513.9 (48.3° PASS)`, `3 → 109.2 / 388.4 (41.5° PASS)`.
    - `contourKinkHinges`: `off → 118.3 / 513.9 (48.3° PASS)`, `on → 115.6 / 432.0 (45.6° PASS)`.
    - `fcNormalWeight`: `0 → 107.0 / 415.5 (unexc50=1, 50.3° PASS; note DIAG rN/b=9.7e+290)`, `4 → 118.3 / 513.9 (0, PASS)`, `16 → 120.9 / 598.3 (71.8° FAIL)`.
    - `depthPower` (adaptive off): `0.8 → 112.4 / 464.0 (41.1° PASS)`, `1.0 → 115.4 / 489.0 (37.2° PASS)`, `1.5 → 120.6 / 537.7 (44.8° PASS)`.
    - `planCurvGain` (weak): `-0.5 → 118.3 / 513.9`, `0 → 122.0 / 523.0`, `+0.5 → 125.7 / 532.4` (all PASS).
    - `maxSpacingM` (saturated at 350 m): `150 → 117.7 / 517.9`, `350 → 118.3 / 513.9`, `700 → 121.4 / 559.9` (all PASS).
    - `canonical` global (`c_g_tip64`, `budget=65536, width=0.015, spacing=0.015, --no-sched-profile, ts=2.5`): `unexc50=0, maxTurn10=51.34°` (1 excused), `ref→rec = 104.3 / 294.1 / 390.2 m`, fails only `FAIL(maxStickTurn)` (`maxTurn3` cleared at 64k).
  - **1D section trace `(29500, 37209) → (31800, 37209)` (`gates/201/gr4_section_trace.png`):**
    - `naive`: drops to `99.7 m` at `x=29874` (spurious 100 m crossings at `29872.5, 29896.7`) before crossing at `30461.2`.
    - `t_base`: smooth single crossing at `x=30475` (`165.3 → 155.2 → 132.2 → 79.2 → 59.6 m`, following the real `72 m` sounding trough at `x=30740–30880`). `c_g_tip32`: single crossing at `x=30469`, with a small non-monotone bump at `x=30140` (`121.1 → 126.5 m` at `30320`).
    - `#200 c_lr_tip32` (exact same mesh vertices as `c_g_tip32`): **systematically 15–41 m shallower** across the entire 50–200 m strip (`140.3, 126.3, 108.0, 64.3, 54.3 m`), creating a false `<100 m` hump (`97.3 m` at `x=30140`) and three crossings (`30097.3, 30155.1, 30437.0`) that shift the 100 m line up to `1021 m` off truth. Contributing causes (not yet ablated separately — see #203): (i) `1/d` graph-Laplacian weights in `LiveCdt::vertexNeighbours` violate linear precision and are degree-biased toward densely digitized 50 m contour vertices, (ii) `4 557 258` in-loop bracket clamps (`max-shift 180.87 m`), and (iii) no biharmonic tension / contour-slope term.
  - **Remaining unreachable residual on GR4APP12 (~300–355 m):** at `(31527, 38333)` and `(31496, 37141)` (inside the NE embayment of the 50 m contour where no intermediate soundings exist between 50 m and 200 m).
- **Verdict (Site 2 — GR4APP12 100 m): REACHED.** Both smoothness (`unexc50=0, gate=PASS`) and bend shape/position (`refMax 965 → 356 m`, visually verified) are reached by converged tensioned biharmonic relaxation (`t_base` simplest; `t_an3` / `t_hinge_an3` best). **H4a and H4b both survive.**

---

## Critic pass (blind review)

- **Verdict:** **blind pass — `narrowed`** (independent `research` subagent in a fresh context read the raw logs, TSVs, `iso_quality.cpp` gate thresholds, and all three gallery PNGs *before* opening `LEDGER.md`).
- **Independent Step 1 agreement:** independently reached the exact same site verdicts (Site 1 not cleanly reached: fake islands around `z=10.0` soundings and ~600 m shelf floor; Site 2 reached by converged `tension` `t_base` / `t_hinge_an3`; `#200 local-relax` fails on both sites with 15–41 m shallow shift on the identical mesh).
- **6 narrowings applied above:** (1) `maxSpacingM × tensionScale` separated as a coupled interaction rather than a single-factor `maxSpacingM` claim; (2) exact `iso_quality` threshold (`unexc50 <= ref + 2`) and the fact that no Site 1 run hit `unexc50 == 0` stated explicitly; (3) `c_g_tip64` failure corrected to `FAIL(maxStickTurn)` only; (4) `c_g_tip32` non-monotone bump at `x=30140` separated from `t_base`; (5) `#200 local-relax` attribution broadened to include `4.56M` clamps and absent biharmonic term alongside `1/d` weights (ablation deferred to #203); (6) unconverged PCG noted on `c_g_b32_noprof` (`4.8e-3`) and `c_g_b64_noprof_ts10` (`2.1e-3`).

---

## Open questions, ranked by the decision they affect

1. **Replace `1/d` weights in #200 `LocalRelaxer` with cotangent / tensioned-biharmonic local relaxation** — directly blocks bringing the BRIEF §1.1 in-loop relaxation to parity with global tension (currently `#200 LocalRelaxer` regresses below `naive` on GR4APP12 due to non-linear-precision `1/d` pull).
2. **Fix scheduler budget starvation (`--sched-profile` `benefitM > 0` class starving zero-benefit coarse faces)** — at `budget=4096..32768`, `canonical` inserts 0 nodes in JP44MONC's site and starves GR4APP12's bend unless `--no-sched-profile` is passed.
3. **Prevent biharmonic fake islands around isolated pinned soundings (`z ≈ L`)** — on JP44MONC's wide shelf, high `tensionScale` smooths the turn at `(11136, 11839)` but spawns closed rings around neighbouring `z=10.00 m` soundings; needs a maximum-principle / monotonicity guard or localized tension length.
4. **Corpus-wide sensitivity & blind (no-answer) control selection** — out of scope for #201; `tensionScale` needs ~2.5 on GR4APP12 (fails at 5–10) vs ~10 on JP44MONC (fails at 2.5), showing that a single global dimensionless `tensionScale` does not transfer across strip widths without a chart-derived scale rule.
5. **Side finding (`DIAG pcg` `rN/b` overflow when `fcNormalWeight = 0`):** `||b|| ≈ 0` causes `rN/b = 1e+290` even though `rN = 1e-10` is converged; guard division by `||b||` in `tension_surface.cpp`.
