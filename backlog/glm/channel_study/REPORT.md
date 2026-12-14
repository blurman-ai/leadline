# Channel / Fairway / Thalweg Study — Overnight Report (backlog/glm/channel_study)

Autonomous idle run of 2026-12-07/08 (queued 19:15, closed ~03:20). The mandate is `IDLE_TASK.md` in
this directory; this report was written incrementally after every milestone (rule 5: resumable, disk-first).
Read "Close-out" first: the run stopped early after a memory incident caused by itself.

## Run environment (verified at start)

- HEAD = `3055e2263fa5ee712f866dbd7a7e3ac4742f4411` (master), tracked files clean; untracked:
  `backlog/glm/channel_study/` (this study) and `gates/153_insert_audit_{fixture,gr4}.txt` (pre-existing).
- `build/` (Debug) and `build_rel/` (Release) built at HEAD; `ctest` under 2 GB cap: 100% green (84 s,
  log `runs/baseline/ctest.log`).
- Baseline corpus snapshot `runs/baseline/`: 51/51 cells ok — 5 probe charts + 5 cross-band pairs +
  7 focus charts, variants `tension` (current defaults), `naive`, `tension_thalweg1` (`--tension-thalweg 1.0`),
  each cell capped (6 GB / 1800 s) and logged. This is the "before" reference for every promoted change.
- Helper scripts (created during preparation, untracked): `run_capped.sh` (capped+logged launcher),
  `run_corpus.sh` (resumable corpus), `compare_corpus.py` (before/after tables, exit 1 = guard worse).
- Known environment traps: `clang-format` in PATH is a broken python shim — use `/usr/bin/clang-format-18`;
  `tools/` has 6 pre-existing format violations and 127 lizard warnings at HEAD, `tests/` 53 lizard warnings;
  `src/geomorph` and `src/interpolate/tension_surface.{h,cpp}` are clean (format/lizard/cppcheck).

## Q1 — Build eyes first: where do channels actually fail today?

### 1a. Quantitative failure map of the current opt-in hook (`thalwegWeight = 1.0`)

Reach-level join of `runs/baseline/probe/*.tension.txt` vs `*.tension_thalweg1.txt` (dev per sample keyed
by (x,y), grouped by `refcomp`, ≥3 samples per reach). Crops in `crops/q1_*.png` (renderer:
`prototypes/render_thalweg_crops.py`), manifest `crops/q1_thalweg_crops.json`.

Corpus-level deltas (positive = hook hurts, m):

| chart / pair | recon Δmean | recon Δp95 | ref Δmean | verdict |
|---|---:|---:|---:|---|
| trench_80 | **−35.7** | — | **−38.3** | huge win: axis follows the true terraced course |
| JP34NC8G (probe) | −3.2 | −13.5 | −1.6 | net win, but mixed at reach level (see below) |
| JP34NC8G__JP54NC8H | +6.4 | +10.8 | −2.6 | recon loses, ref wins |
| GR4APP12 / GR3CFQQK / AU439145 | +0.4 / +0.1 / +0.1 | +1.9 / +0.4 / +1.3 | +0.2 / +0.1 / −0.1 | noise-level |
| US3EC08M (probe) | **+5.1** | **+25.0** | **+5.0** | the known regression |
| US3EC08M__US5BALAD | **+11.3** | **+38.3** | +3.9 | the biggest corpus damage |

Worst regressed reaches (mean Δdev, m): `US3EC08M` rc=1687 @ (41794,56535) **+37.2** (worst sample +804!),
rc=92 @ (32987,68220) +43.7 (strip width ≈3.5 km), rc=26 @ (27284,105569) +15.9; `JP34NC8G` rc=143 @
(39169,2132) +75.7; `GR3CFQQK` rc=59 @ (15917,30926) +26.9. Best improved: `JP34NC8G` rc=11 @ (73291,17832)
**−117.5**; `trench_80` everywhere (−38.2).

### 1b. What the crops show (visual verdicts)

- `trench_80` (`crops/q1_improve_trench_80_rc0_0_4703.png`): the true 220 m isobath is a terraced
  staircase; plain `tension` smooths it into a ramp (corner-cutting), the hook follows the stairs.
  The hook's core value: **along-axis conductance lets deep water propagate along the course without
  cross-axis averaging** — exactly the "extend inshore instead of bridging" behavior the task wants.
- `US3EC08M` rc=29/31 (`q1_REGRESS_US3EC08M_rc29/rc31.png`): on wide flat bays the hook **chords the
  hidden isobath straight across** the flat along the pocket's medial axis, while the truth meanders
  around shoals (6.4, 2.4 m soundings). The skeleton axis of a wide bay is NOT the true isobath course.
- `JP34NC8G` rc=11 (`q1_improve_JP34NC8G_rc11.png`): at a narrow meander bend around a 0.2 m shoal,
  plain tension bridges across the bend mouth; the hook follows the whole meander → −117.5 m.
- `JP34NC8G` rc=143 (`q1_REGRESS_JP34NC8G_rc143.png`): the reconstruction becomes **angular** — long
  straight chords with sharp kinks along skeleton polylines (piecewise-constant orientation field,
  unweighted segment accumulation lets 1-cell junction segments twist the field).
- `GR4APP12` rc=21, `GR3CFQQK` rc=59 (`q1_REGRESS_*.png`): the same chord-across-the-bay-mouth /
  cut-the-S-bend failure on medium-scale flats, smaller magnitude.

### 1c. Root cause (mechanism reading)

`applySkeletonAxisBoost` (src/interpolate/tension_surface.cpp) is plan-domain anisotropy: it averages
skeleton-segment directions into a per-vertex orientation field (unweighted — a 1-cell junction segment
counts as much as a 500 m axis run) and scales cotangent conductance along it on ALL classified flat
faces. It is blind to (a) whether the flat is a true narrow corridor or a wide bay (floodFlatClass calls
both "flat"), (b) where the real deep course runs inside the flat, (c) axis kinks. Hence: wins where the
axis coincides with the true course (trenches, narrow bends), losses everywhere else, and facet artifacts
at axis junctions.

## Q2 — Clean-room channel mechanisms (design, prototype, verify)

### 2a. Hypotheses

- **H1 (corridor gate — the promoted one):** a skeleton component earns the axis boost only when its
  flat corridor is channel-like: the component's max half-width (axis midpoint → nearest chart
  constraint, world m) stays within `thalwegMaxCorridorM`. Wide bay flats keep the isotropic default.
  Public basis: medial-axis corridor shape measures (Thibault & Gold 2000 — elongation/width from the
  medial axis; Prasad 1997 chordal axis), consistent with the #119 non-DRGARE corridor signature
  ("near-parallel sides, narrow relative to length"). The probe's own `width` field cannot gate this:
  trench_80 (win) and US3EC08M rc=31 (loss) both have strip width ≈3.2–3.6 km — the discriminator is
  the width of the FLAT POCKET around the axis, not of the whole strip.
- **H2 (length-weighted orientation):** weight each segment's double-angle direction contribution by
  its world length, so long coherent axis runs dominate junction chatter; targets the angular-facet
  artifacts (JP34NC8G rc=143). Same code path, no new params.
- **H3 (longitudinal sounding-anchored thalweg profile, height-domain spine — not attempted tonight):**
  enforce z along the axis from nearby soundings instead of plan-domain anisotropy. Deferred: needs a
  deepening-direction detector and monotone anchoring; recorded for a future ticket (#119 boundary).

A faithful Python prototype of the cotan+PCG solver is out of scope; the C++ mechanism IS the prototype
vehicle (as allowed by the mandate), validated by corpus + crops. Python is used for the reach-diff and
crop rendering (prototypes/).

### 2b. Implementation (final tree)

- `measureAxisCorridors` (once per surface build, only when `thalwegWeight > 0`): skeleton segments on
  classified flat faces, each with its corridor half-width (segment midpoint → nearest chart constraint,
  `SegmentIndex`); `AxisCorridor` owns copies of the segments.
- `applySkeletonAxisBoost`: skips segments whose half-width exceeds `thalwegMaxCorridorM` (0 = off =
  previous behavior); the kept ones accumulate orientation exactly as before (`addAxisDirection`).
- `addBankPitGuidance`: with the gate on, a pit lift is applied only when `insideNarrowCorridor` — the
  pit centroid lies within 2× the nearest axis half-width + 100 m of an axis whose corridor is ≤ gate.
- Stats under `LL_LOG=THALGATE`. CLI: `--tension-thalweg-max-width M` in `naive_worst_probe`,
  `crossband_bench`, `section_profile`; `section_profile` also gained `--tension-thalweg W`,
  `--tension-bank W`.

### 2c. Gate calibration (THALGATE measurement, sweeps 1–3)

Per-component/per-segment corridor half-widths (axis midpoint → nearest chart constraint), full charts
with `thalwegWeight = 1`: `trench_80` max 187 m (all narrow); `JP34NC8G` p50 67 / p90 333 / max 1330;
`US3EC08M` p50 109 / p90 432 / **max 1549** + **982 pit lifts** (vs 13 on trench_80); `GR4APP12` max 1483.

- **Sweep 1 (axis-boost gate only, pit lifts untouched):** US3EC08M recon stays 174.3–175.4 (tension
  170.2, ungated thalweg 175.3) — the axis gate alone does nothing. Verdict: the US3EC08M damage is
  dominated by the **P6 pit lifts** (height-domain deep-bias weighted by the same `thalwegWeight`),
  exactly the documented `#159` failure ("floodFlatClass treated wide flat bays as channel pits").
- **Sweep 2 (axis gate + pit gate "nearest narrow axis within 3×gate"):** US3EC08M 172.7 at gate=300
  (regression +5.1 → +2.5), but JP34NC8G loses most of its −3.1 win (585.7 → 588.3). No gate value wins
  everywhere; trench_80 keeps −36 at every gate (maxHalf 187 < 300).
- **Memory lesson:** sweep-2's first US3EC08M rows (169.7) were produced by a build with dangling
  `AxisSegment *` pointers into a dead local vector (undefined behavior — the chart did not crash but
  the numbers were garbage). Fixed by owning copies (`std::vector<AxisSegment>`); every affected run was
  re-measured on the fixed build. Never trust survivors of a memory bug.
- **Why half-width alone is a weak discriminator:** on open shelves the flat pockets are mostly narrow
  (US3EC08M meanHalf 179 m) — the bay "chord" is a COLLECTIVE effect of thousands of small pockets plus
  hundreds of pit lifts, not one wide corridor. Sweep 3 therefore sharpens the PIT gate to an
  inside-corridor test (the pit must sit within 2× its nearest axis's half-width + 100 m junction
  margin, and that axis's corridor must be ≤ gate), while the axis gate stays a plain width test.
- **Sweep 3 (inside-corridor pit gate; still with H2 length weighting active):**

| chart | plain tension | hook, gate 0 | gate 300 | gate 500 | gate 800 |
|---|---:|---:|---:|---:|---:|
| US3EC08M recon (m) | 170.2 | 175.3 | 174.2 | 173.4 | 173.4 |
| JP34NC8G recon (m) | 588.8 | 585.7 | 588.9 | 587.7 | 588.4 |
| trench_80 recon (m) | 104.3 | 68.6 | 68.6 | 68.6 | 68.6 |
| GR4APP12 recon (m) | 40.5 | 40.9 | 41.1 | 41.1 | 41.1 |

  THALGATE on US3EC08M: gate 300 skips 2458 of 14446 axis segments and 502 of 982 pit lifts; gate 800
  skips 239 and 370. The US3EC08M regression shrinks monotonically with a tighter gate (+5.1 → +4.0 at
  300) but never disappears, and JP34NC8G's −3.1 win turns into +0.1 at gate 300.

### 2d. Verdict

- **H1 (corridor-width gate) — NOT promoted.** Width of the flat corridor does not separate the reaches
  where the hook wins from those where it loses on real charts: US3EC08M flat pockets are mostly narrow
  (mean half-width 179 m), the damage is collective (hundreds of pit lifts), and the only gate value that
  helps US3EC08M also removes JP34NC8G's gain. The code stays in the tree as an **opt-in** parameter
  (`thalwegMaxCorridorM`, default 0 = previous behavior) because it is the only knob that reduces the
  US3EC08M regression while keeping the trench_80 win intact.
- **H2 (length-weighted orientation) — REVERTED.** It did not remove the angular facets and it cost
  JP34NC8G part of its win (585.7 → 587.3 with gate 0).
- **H3 (longitudinal sounding-anchored thalweg profile) — NOT attempted.** The evidence points here:
  the hook is plan-domain only, the true course inside a flat is set by the deep soundings, and that is
  exactly the height-domain spine `src/geomorph/thalweg.h` was meant to provide.
- **What the tree contains now vs. what was measured:** sweeps 1–3 ran with H2 active. The tree has H2
  reverted, so with `thalwegMaxCorridorM = 0` it is byte-identical to the ungated behavior (verified:
  `trench_80` + `--tension-thalweg 1.0` reproduces the baseline dump byte for byte), and **the gate > 0
  behavior of the final tree was not re-measured on real charts** (the deterministic corpus run was
  stopped — see the incident section).

### 2e. Measurement caveat found on the way: the probe is not run-to-run deterministic

Same binary, same flags, US3EC08M: recon mean 170.07–171.41 across four plain runs; byte-identical with
ASLR off (`setarch -R`). Up to ~1.3 m on the two big charts, 0.00 m on 8 of 17 cells. Details and the
per-cell table: `DEFECT_ASLR.md`. Consequences: the hook's US3EC08M regression (+4…+5 m) is above
the wobble and is real; every gate delta of ≤ 1.3 m on US3EC08M in the sweeps is within noise. All later
study runs go through `run_capped.sh`, which now applies `setarch -R`.

## Q3 — Zero regression on the full corpus

**Not proven — not completed.** What exists:

- Default path: with `thalwegMaxCorridorM = 0` nothing changes (byte-identical dump on `trench_80`,
  `--tension-thalweg 1.0`; the code path with the gate off performs the same operations in the same order).
- Deterministic partial snapshot `runs/base2/` (18 cells, `tension` variant, all 17 charts/pairs) — used
  only for the wobble table above.
- The 5 cross-band pairs with the gate enabled were **not** run deterministically; the Band-5 `p95_over`
  guards with the gate on are **not** measured. No number in this report supports a "zero regression"
  claim for any gate value.
- Invariants (`originals == 0`, `bracket_viol == 0`, `danglingInteriorEnds == 0`, `isobathOnLand == 0`)
  were not re-measured on real charts with the gate on.

## Q4 — Documentation

- This report; two defect notes (`DEFECT_ASLR.md`, `DEFECT_RUNAWAY_MEMORY.md`).
- `docs/GEOMORPH_PRINCIPLES.md` was deliberately **not** changed: P6/P7/P9 status and defaults did not
  change, and the gate numbers are not deterministic yet. Proposed text once re-measured deterministically:
  P6/P7 stay OPT-IN; add "the US3EC08M regression is dominated by the P6 pit lifts, not by the axis boost;
  a corridor-width gate reduces but does not remove it".

## Rejected / abandoned ideas (and why)

| idea | outcome |
|---|---|
| width gate on the axis boost only | no effect on US3EC08M (174.3–175.4 for any gate) — pit lifts dominate |
| "nearest narrow axis within 3×gate" pit gate | halves the regression, kills JP34NC8G's win |
| inside-corridor pit gate | +4.0 m left on US3EC08M at gate 300, JP34NC8G win gone |
| length-weighted orientation (H2) | reverted: no visual gain, costs accuracy |
| real-data crops as gate fixtures | the "wide bay" crop had only narrow corridors (max 270 m) — crops do not reproduce the regime |
| synthetic closed-ring bay for the unit test | runaway memory, 25–26 GB, two OOM kills (`DEFECT_RUNAWAY_MEMORY.md`) |

## Incident (my fault)

Two uncapped runs ate all RAM and were OOM-killed (`scratch_gate_probe` 21:38, 26 GB; `leadline_tests`
23:45, 25 GB). This broke IDLE_TASK.md rule 2. The test was removed from `tests/`, the rebuilt test
binary and the scratch binaries were deleted. Details: `DEFECT_RUNAWAY_MEMORY.md`.

## Close-out (2026-12-08 ~03:20)

### Tree state

| file | change |
|---|---|
| `src/interpolate/tension_surface.h` | +3: opt-in parameter `thalwegMaxCorridorM` (default 0 = previous behavior) |
| `src/interpolate/tension_surface.cpp` | +180/−17: `AxisCorridor`, `measureAxisCorridors`, `buildConstraintIndex`, `insideNarrowCorridor`, `addAxisDirection`; gate in `applySkeletonAxisBoost` and `addBankPitGuidance`; `THALGATE` log |
| `tools/naive_worst_probe.cpp`, `tools/crossband_bench.cpp` | +5 each: `--tension-thalweg-max-width M` |
| `tools/section_profile.cpp` | +21: `--tension-thalweg-max-width M`, `--tension-thalweg W`, `--tension-bank W` (separate `parseGeomorphFlag`) |
| this directory | `IDLE_TASK.md`, `REPORT.md`, `DEFECT_ASLR.md`, `DEFECT_RUNAWAY_MEMORY.md`, helper scripts, `summary_runs.tsv`, `crops/`, `prototypes/` |

`runs/` (raw dumps, 1.4 GB) is gitignored; the dumps themselves were retired on 2026-12-14
(`RUNS.md`, `RUNS_MANIFEST.tsv` — logs and exit statuses kept, `*.txt` deleted). Every number quoted
above is in `summary_runs.tsv` (124 cells, `prototypes/summarize_runs.py`). `tests/` is untouched.

### Verification on the final tree

- Build: Release (`leadline_core` + 3 tools + `leadline_tests`) and Debug (`build/`, all targets) OK,
  one compiler process at a time (`-j1`), 80 s total.
- `ctest` in `build/` under `ulimit -v` 2 GB via `run_capped.sh`: **100% tests passed, 0 failed out of 2**,
  101 s, peak RSS 76 MB (`runs/final/ctest.*`).
- Format: `clang-format-18 --dry-run --Werror` clean on all 5 files. Lizard: 0 warnings in the three files
  that were clean at HEAD; `crossband_bench.cpp` 8 → 8 and `naive_worst_probe.cpp` 3 → 3 (pre-existing).
  cppcheck clean on `tension_surface.cpp`.
- Byte-identity of the default path (gate off) with the pre-study behavior: verified on one real chart
  (`trench_80`, `--tension-thalweg 1.0`); argued from the code for the rest (same operations, same order).

### Is the gate ready to commit? Not by the project's own bar — committed anyway on the author's decision

The run's recommendation was to leave the gate uncommitted: it has no unit test (the attempt caused the OOM
incident and was removed), its effect on real charts is within the measurement wobble for the only chart it
helps, and the full-corpus guard run with the gate on was never completed.

The author decided on 2026-12-08 to commit and push everything together as is. So the gate is on `master`
as an **opt-in experiment**: default off, default path unchanged. The open items below are still open.
Related tickets of the 2026-12-08 audit: #167 (confidence intervals — the ASLR wobble of `DEFECT_ASLR.md`
belongs in every interval), #170 (tension_surface promotion gate — measure under `setarch -R` until the
nondeterminism is fixed), #164 (reproducible gate trail).

### Not done, and why

| item | why |
|---|---|
| unit test of the gate | synthetic trigger geometry ran away to 25–26 GB; removed from `tests/` |
| longitudinal / cross-channel vertical profiles (Q1) | only plan-view crops were produced; `section_profile` was extended but not exercised on the failure reaches |
| Python prototypes on channel patches (Q2) | the C++ mechanism was used as the prototype vehicle; no `prototypes/*.py` experiment was written |
| P9 (fluvial bend asymmetry) on real bends | not reached |
| full deterministic corpus with the gate on, Band-5 guards, invariants (Q3) | run interrupted at 23:45 and not restarted after the memory incident |
| before/after crops in `gates/` | crops exist only under `crops/` (before-state only) |
| `docs/GEOMORPH_PRINCIPLES.md`, `DECISIONS.md` | status/defaults unchanged; numbers not deterministic |
| root causes: ASLR nondeterminism, runaway memory on the ring geometry | documented, not fixed |


