# Overnight Task — Where the canonical surface loses the hidden isobath, and what fixes it

Autonomous idle run. No questions to the author until the end of the run: every permission is in this
file, every missing fact is in the repository files and in the diagnostic tree named below. This is a
**research run**: a measured "no, this hypothesis does not hold" is a full result. A fix that is not
proven is not a result. Do not stretch numbers to make something "win".

## 0. Where you work

- Worktree `/home/localadm/projects/leadline_glm_night_hinge`, branch `glm/night-hinge`, created by you
  from commit `dc40ba2`: `git -C /home/localadm/projects/leadline worktree add
  /home/localadm/projects/leadline_glm_night_hinge -b glm/night-hinge dc40ba2` (the base is pinned: master
  may move when the #195 tooling PR merges, and the patch is cut against dc40ba2).
  Then apply the diagnostic patch from this directory: `git apply backlog/glm/hinge_study/diag.patch`
  (copy the patch from the main clone first; it is untracked there) and commit it as the first commit
  `diag: #195 tooling baseline (ref-originals contract, hash fix, holdout records, sched diag, mask decoupling)`.
  This worktree is the only tree you edit. Never touch the main clone or any other `leadline-*`
  worktree. `/home/localadm/projects/leadline-195-diag` is **read-only** for you: its `diag/` holds
  every earlier measurement and script referenced here.
- Data: `ln -s /home/localadm/projects/leadline_glm_night_floors/data-local/crossband_typed data-local/crossband_typed`
  (typed `.chart` files of the 24 corpus cells). Corpus pairs: `backlog/glm/tension_gate/corpus_full.txt`
  (17 pairs), split `corpus/tune.txt` / `corpus/holdout.txt`.
- Build: `cmake -S . -B build/release -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON` and
  `build/debug` for `ctest`. **Build with `-j2` at most.**
- Launcher: copy `backlog/glm/channel_study/run_capped.sh`, change `RUNS`. Every heavy binary
  (bench, ctest, new tools) runs through it with `setarch -R` and nothing else.
- Scripts already written (copies in `backlog/glm/hinge_study/scripts/`; fix their hard-coded root
  `~/projects/leadline-195-diag` to your worktree before use): `multi.py` (multi-zone tuner, held-out
  check), `zb_scan.py` (zone-B section scan), `zb_trace.py` (scheduler journal trace), `pos_ab.py`
  (positional truth-isobath A/B), `tune.py` (single-chart coordinate descent).
- Read first: `AGENTS.md`, `docs/RESEARCH_LOOP.md`, `backlog/README.md` (insertion promotion rules),
  `backlog/wip/195_profile_warp_slope_line_heights.md`, `backlog/wip/191_derivative_height_evidence_contract.md`,
  `/home/localadm/projects/leadline-195-diag/diag/RESULTS.md` (all findings of 2026-12-11/12, newest at the end),
  and `/home/localadm/projects/leadline-195-diag/diag/tune/multi/tune.log` (multi-zone tuning; it may have
  finished after this file was written — use its `BEST` line if present).

## 1. What is already established (2026-12-11/12, author + Claude, worktree `leadline-195-diag`)

**Measures.** The ratio to `naive` is **not** a quality measure: naive cannot be better than the method;
if it "wins", that is a bug in the method or in the instrument. Naive is only a tripwire. Quality is
measured against truth and variant against variant:

- *Hidden isobath, same chart* (primary). `crossband_bench --holdout 0 --holdout-records PATH`: one rung
  is removed, the surface rebuilt, the reconstructed isobath of that level compared with the hidden one.
  Use **direction 1 rows only** (sample on the hidden rung → nearest reconstructed point): their positions
  are identical for every configuration. Use all dir-1 rows, not only `bracketed=1` — the bracketed flag
  changes with the configuration (found the hard way: zone windows emptied out). Cap a deviation at 2 km.
  Direction 0 (reconstruction → hidden) is the second axis: it catches spurious isobath loops; report it
  together with the reconstructed component count (`XB holdout_iso comps=`).
- *Truth isobath, crossband* (secondary). `--iso-records`: per truth-isobath point, `pos` = distance to the
  variant's own isobath of the same level extracted at `L + 1e-3` (so a flat terrace lying exactly at the
  level is charged its width — the old depth metric rewarded naive terraces). Split by zone of chart
  agreement (`dsame` in `leadline-195-diag/diag/corpus_iso/*.dist.tsv`): where the two charts disagree by
  hundreds of metres no surface parameter can match truth.

**Zone B (GR4APP12, hidden 100 m, window x 35–36 km, y 41–42 km).** Truth profile across the strip
(full-chart section): 50 m at s = 300, 96 m at s = 500, a terrace 101–104 m to s = 700 (charted soundings 93
and 105 m sit on it), then a gentle slope to 200 m. The slope above the 50 m contour (≈ 0.2–0.25) simply
continues below it. Canonical = naive there: the 100 m isobath at s = 678 instead of 520, all 82 samples
displaced deeper-ward, mean 106 m. Three layers cause it:

1. *Scheduler starvation.* Shoulder faces (50 m contour → 93/105 m soundings) are `candidate_path`, but
   `soundingBlendAlpha` is 0 within `max(0.25 w, 200 m)` ≈ 400 m of any sounding, so their height is P1 and
   their benefit is 0; all 4096 inserted vertices had benefit > 0, so the zero-benefit class is never
   reached. Some are also refused by spacing (`0.15 × width` = 238 m, larger than the faces).
   `src/interpolate/insert_generators.cpp` (`applyProfileSpanHeight`, `soundingBlendAlpha`, `proposeCoarse`).
2. *Contour hinge (bug, fixed in the patch).* `zeroCurv` was built when
   `navierContours || fcNormalWeight > 0`, so `--no-tension-navier-contours` was dead at the default FC
   weight (bit-identical output). The patch builds it from `navierContours` only (defaults unchanged).
   The mask zeroes `Δz` at every constrained contour vertex: each contour is a hinge, the slope of the
   neighbouring strip never reaches the free nodes. `src/interpolate/tension_surface.cpp`
   (`applyTensionH`, `solveFieldInSpace`).
3. *Harmonic share.* `epsHarm = 1/(tensionScale · medianEdge)²`. With dense shoulder nodes: tensionScale
   0.5 → 196 m, 2.5 → 156 m, 10 → 102 m.

With dense nodes (`--sched-budget 200000 --sched-spacing-width 0.05`), hinge off, FC 16, tensionScale 10:
zone B 106 → 66 m, crossing at s = 570 (truth 520). **But hinge-off everywhere creates spurious loops**
(components 12 → 21 on GR4, 64 → 100 on JP34; recon mean worse on all 4 charts). Dense + hinge on +
tensionScale 10 is better on all 4 test charts in both directions (GR4 119/123 → 94/106, JP34 348/376 →
300/366, JP44 117/95 → 110/82, GR3 139/74 → 137/73) at 5–6× time and ~1 GB RSS.

**Zone A (GR4, x 13–14 km, y 2–3 km).** Coordinate descent found 357 → 42 m (dir 1, fixed 63 samples).
Ablation on 16 train windows of 4 charts with a held-out check: only `tensionScale 10`, a larger budget and
`--no-sched-profile` carry the held-out gain (≈ 5 %); `aniso 0` and `spacing-width 0.05` were fitted to
zone A and hurt held-out.

**Tripwire hits not yet explained.** `US3EC08M__US5BALAF`, charts-agree zone, 178 truth points: canonical
884 m vs naive 214 m (positional metric). `GR3CFQQK`: naive ≈ canonical on the hidden isobath
(138/70 vs 139/74).

## 2. Questions for tonight, in priority order (commit after each)

Each question ends with a verdict: **found** (cause + evidence + fix with a unit test) or **not found**
(what was tried, the measurements, why it does not hold). Both are deliverables.

**Q1. A local hinge criterion.** The hinge is right where the profile breaks at the contour and wrong where
it continues. Find a per-contour-vertex (or per-contour-segment) rule, computable from the chart alone,
that decides whether `Δz = 0` applies. Candidate evidences (measure, do not assume): agreement of the
outer-strip slope with a sounding on the far side; ratio of the two strip widths; the C1 Hermite strip
profile (`StripProfile`) versus the linear one at the nearest sounding; DEPARE. Implement as a mask
built per vertex. Success: zone B ≤ 75 m **and**, on the 4 test charts (GR4APP12, JP34NC8G, JP44MONC,
GR3CFQQK), recon components ≤ base + 10 % and dir-1 / dir-0 means not worse than "hinge on" with the same
nodes. Then the 17-pair corpus (tune split to choose, holdout split to report).

**Q2. Shoulder allocation.** Is zero-benefit starvation by `soundingBlendAlpha` a design choice or a bug?
Measure what the scheduler would insert there if shoulder faces were ranked by resolution (geometry-only
control, mandatory per `backlog/README.md`), with the budget unchanged. Separate mesh-resolution effect
from height-evidence effect. Is dense (200k) needed, or is it only the shoulder that matters? Report the
node count / time / RSS trade-off.

**Q3. Is `tensionScale` 10 real?** Corpus, both splits, both measures, with and without dense shoulders,
with the PCG residual (`LL_DIAG=1`) — a larger tension length must not just stop the solver early.
Does `--no-sched-profile` help because the profile heights are wrong, or because they are only a PCG init
and the solve ignores them? (#191 contract: proposal heights are the PCG init and the optional warp soft
target only.)

**Q4. The tripwire hits.** `US3EC08M__US5BALAF` agree<50 zone and GR3. Cut sections the way zone B was cut
(`--section`, `--holdout-section`, `zb_scan.py`), find which layer makes canonical lose to P1 there. A
bug in the instrument counts as found.

Not tonight: default flips, promotion of anything, web product, `tension` variant.

## 3. Deliverables

1. `backlog/glm/hinge_study/REPORT.md`: per question — hypothesis, what was run (exact commands),
   numbers (tables), sections or crops you looked at yourself, verdict found / not found, and the next
   step you would take. Plus proposed wording for a DECISIONS entry and for the #195 ticket.
2. Code changes on `glm/night-hinge` only, each behind a flag that keeps the old behaviour reachable,
   each with a unit test. Invariants stay 0 (originals, bracket, dangling interior ends, isobath on land).
   Debug `ctest` green, scoped lint green (`~/.local/bin/lizard` directly: `scripts/lint.sh` reports
   "lizard: OK" without running it).

## 4. Rules

- **Memory (Legion froze and rebooted on 2026-12-11 from parallel load):** at most **2 heavy jobs at once**,
  `-j2` builds, `ctest -j1`, cap 4 GB per job (dense runs take ~1.2 GB), 2 GB for `ctest`. Check
  `free -g` before each batch; if available memory is under 6 GB, wait.
- Never kill by `pkill -f PATTERN` if the pattern is also in your own command line.
- Git: local commits on `glm/night-hinge` only; this file is the explicit command to commit. No push, no
  PR, no merge. Do not edit `DECISIONS.md`, `STATUS.md`, `JOURNEY.md`, `TIMELOG.md` or ticket files:
  propose text in the report.
- Never present a ratio to naive as a quality figure. Naive appears only as the tripwire column.
- Repository files in English; the final chat report in Russian. Time: about 8 hours; minimum Q1 + Q4.
