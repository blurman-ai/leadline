# 201 — Inverse experiment: what the model can reach on two frozen sites

- Stage: 4 research
- Module: research (instruments + opt-in flags)
- Size: at most one agent-day
- Depends on: #198, #199, #200 (all merged)
- Filed: 2026-12-14, split from #195
- Closed: 2026-12-14 (blind critic pass: `narrowed`, all 6 narrowings applied in `backlog/glm/201/LEDGER.md`)
- Method: `docs/RESEARCH_LOOP.md` "The iteration"; ledger in `backlog/glm/201/LEDGER.md`; gallery notes in `backlog/glm/201/GALLERY.md`
- Prior evidence: `backlog/glm/inverse_study/HANDOFF.md` in archive branch `codex/195-inverse`, commit `c927e09`

> **All results below are labelled "with answer" (BRIEF §7, AGENTS.md §5).** They measure what the §1.1 surface model can reach when the hidden charted isobath is visible while scoring. Product default is unchanged (#161).

## Goal
With the hidden isobath visible while scoring ("with answer", BRIEF §7), find which settings of the §1.1 controls reproduce it — placement/density, slope targets at contour vertices, relaxation parameters — on two frozen sites:
- **Site 1:** JP44MONC, hidden 10 m, around sounding `(11136.15, 11839.27)` (`z = 10.00 m`);
- **Site 2:** GR4APP12, hidden 100 m, the bend of `gates/195_inverse_shape.png` (spike at `(29874, 37204)` m).

## Result per site (with answer)

### Site 1 — JP44MONC, hidden 10 m (`ref_sample_n=5930, hash=728a922beb8e30dd`, local 4×4 km `n_ref=291`)
- **Verdict: PARTIALLY REACHED (not cleanly reached).**
- **Best scalar run:** `tension` with `--tension-max-spacing 100 --tension-max-free 150000 --tension-scale 10.0 --no-tension-adaptive-power --tension-power 1.5 --tension-pcg 5000` (`rN/b = 6.6e-11`): eliminates the spike at `(11136.15, 11839.27)` (`< 40°`) and passes the `#198+#199` scalar gate (`unexc50=1` at `57.52°`, `gate=PASS`), local `ref→rec` mean/p95/max = `290.6 / 593.9 / 610.5 m` (vs `naive 492.8 / 1126.9 / 1181.3 m`). **No run hit `unexc50 == 0`.**
- **One-factor sensitivity around `t_ms100_ts10`:**
  - `maxSpacingM × tensionScale` is a coupled interaction: at `ts=10`, lowering `maxSpacingM` (`350 → 100 → 60 m`) cuts `unexc50` (`3 → 1 → 1`, `102.4° → 79.8° → 58.9°`); at `ts=2.5`, lowering `maxSpacingM` worsens spikes (`5 → 6 → 8`, `115.9° → 158.0°`). Raising `ts` (`2.5 → 20`) smooths turns (`158° → 65°`) at the cost of `recMax` (`647 → 899 m`).
  - `depthPower`: `0.7 → 85.5°`, `1.0 → 79.8°`, `1.5 → 57.5° (PASS)`.
  - Contour-vertex controls (`anisoGain`, `planCurvGain`, `fcNormalWeight`, `navierContours`): **0.0 m positional effect and < 0.02° turn effect** (nearest 5 m contour is 6.2 km away, nearest 20 m contour is 8.9 km away).
- **Unreachable places & traces (`gates/201/jp44_reachability.png`):**
  1. Biharmonic overshoot at `tensionScale >= 10` spawns **two fake closed 10 m islands** around neighbouring pinned `z = 10.00 m` soundings `(10095, 12286)` and `(9820, 14060)–(10136, 14780)` (`recMax 647 → 877–910 m`).
  2. Positional floor `refMax ≈ 596–614 m` at `(9753.6, 10374.2)` is structurally unreachable under exact sounding pinning (`BRIEF §1`): on this 15 km contourless shelf, the charted 10 m contour sits ~500 m east of pinned `z = 10.00 m` sounding `(9022.6, 10067.2)` (cartographic shoal bias).
  3. With `--sched-profile` ON, `canonical` (both global and `#200 --sched-local-relax`) inserts **0 nodes** in the site even at `budget = 32 768` (`segs=17`, byte-identical to `naive`).

### Site 2 — GR4APP12, hidden 100 m (`ref_sample_n=10873, hash=588d4595e7573a40`, crop 8×8 km `n_ref=2312`)
- **Verdict: REACHED (by converged global tension; NOT reached by `#200 --sched-local-relax`).**
- **Simplest reaching setting:** default `tension` with converged PCG (`--variant tension --tension-pcg 5000`, `rN/b = 7.4e-12`): `unexc50=0, maxTurn10=48.32° (PASS)`, crop `ref→rec` mean/p95/max = `118.3 / 329.8 / 513.9 m`, `rec→ref` p95/max = `273.6 / 381.8 m` (vs `naive`: `unexc50=13, 132.0°, FAIL, refMax=965.0 m`).
- **Best one-control / two-control reaching settings:**
  - `+ --tension-aniso 3.0`: `unexc50=0, maxTurn10=41.45° (PASS)`, `ref→rec = 109.2 / 295.6 / 388.4 m`, `recMax = 324.4 m`.
  - `+ --tension-contour-kink-hinges --tension-aniso 3.0`: `unexc50=0, maxTurn10=43.23° (PASS)`, `ref→rec = 104.9 / 279.0 / 355.7 m` (−63% vs naive), `recMax = 324.5 m`.
- **One-factor sensitivity around `t_base`:**
  - `tensionScale` has a narrow PASS window around `2.5` (`0.5/1.0/5.0/10.0` all FAIL; `5.0/10.0` create overshoot loops with `recMax = 1150–1208 m`).
  - `navierContours = off` gives the biggest positional drop (`refMax 514 → 294 m`) at the cost of 1 unexcused turn (`52.5°`, scalar `PASS`; breaks when combined with `aniso=3`).
  - `anisoGain` (`0→1→3`: `578→514→388 m`, `49.4°→41.5°`) and `contourKinkHinges` (`514→432 m`, `48.3°→45.6°`) improve both axes cleanly.
  - `fcNormalWeight` (`0→416 m` with 1 kink; `16→598 m FAIL`), `depthPower` (`0.8→464 m`, `1.5→538 m`), `planCurvGain` (weak, `514–532 m`), `maxSpacingM` (saturated at 350 m).
- **Why `#200 --sched-local-relax` fails here (`gates/201/gr4_section_trace.png`):**
  - On the identical 32 768-node fine mesh (`--no-sched-profile`), `#200 local-relax` (`r=250..2000 m, s=4..64`) regresses below `naive`: `unexc50 = 12–18`, `maxUnexc10 = 102.7°–152.7°`, `refMax = 1021–1025 m`.
  - 1D section `(29500, 37209) → (31800, 37209)` shows depths systematically 15–41 m shallower across the strip (`4.56M` clamps, `1/d` non-linear-precision weights pulling toward dense 50 m contour vertices, and no biharmonic tension term), producing three spurious 100 m crossings.
- **Unreachable residual (~300–356 m):** NE embayment `(31527, 38333)` / `(31496, 37141)` where no source soundings exist between 50 m and 200 m.

## How it works
- `tools/iso_quality.cpp` now supports passing `--chart <cell> --holdout <L>` alongside `.plot` files, building the `#199` `IsoBreakField` / `IsoStrip` on `holdOutLevel(chart, L)` and calling `analyzeIsoQuality(segs, field, strip)` so `#198` smoothness and `#199` excused/unexcused breaks are scored together on every candidate plot.
- `tools/plot_inverse201_gallery.py` renders the 4-panel site comparisons and 1D section trace directly from C++ `.plot`/`.tsv` outputs and source `.chart` files (`gates/201/*.png`).

## What controls it
- Existing `crossband_bench` schema flags (`--sched-*`, `--tension-*`, `--variant canonical|tension|naive`).
- `iso_quality --chart <cell> --holdout <L> [--bbox x0,y0,x1,y1] [--worst N] file.plot ...`.

## What it connects to
- Uses `#198` (`src/validate/iso_quality.*`, `strip_bench.*`), `#199` (`IsoBreakField`, `IsoStrip`), `#200` (`--sched-local-relax`, `LocalRelaxer`), and `#196` typed inputs (`data-local/crossband_typed_194/`).
- Spawns follow-up tickets:
  - `#203` — Replace `1/d` weights in `#200 LocalRelaxer` with linear-precision / tensioned local relaxation.
  - `#204` — Fix scheduler budget starvation (`--sched-profile`) and biharmonic fake islands around isolated `z ≈ L` soundings (+ `DIAG pcg` `||b||==0` guard).
  - `#205` — Corpus-wide §1.1 control sensitivity, spatial scale of variation, and blind (no-answer) selection.

## Diagnostics
- Full strong-inference ledger with pre-run predictions, raw paths, and blind critic report: `backlog/glm/201/LEDGER.md`.
- Gallery description & replay command: `backlog/glm/201/GALLERY.md`, images in `gates/201/`.
- Verification: `scripts/check.sh` green (`scripts/lint.sh` + Debug build + `ctest` 3/3 passed).
