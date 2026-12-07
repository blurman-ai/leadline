# 158 — Reach Study of `tension_surface`: Close vs. Far, Parameter Sensitivity, and Moving Bad Reaches

- Stage: 4 (interpolation & surface reconstruction)
- Module: INTERPOLATE / VALIDATE
- Complexity: medium — resumable reach-level study over `tools/naive_worst_probe` + `tools/crossband_bench` on real ENC charts, per-reach zoom rendering, and open-ended prototyping of levers/methods that move bad reaches closer
- Depends on: `tension_surface` (`4fa6281`)
- Blocks: next surface-reconstruction step

---

## Questions to Answer (Direct, Concrete, Visual)

1. **Q1 — Where does `tension_surface` land close vs. far from the hidden isobath?**
   On real ENC charts (`GR4APP12`, `US3EC08M`, `GR3CFQQK`; optionally `AU439145`, `JP34NC8G`), identify **5 concrete "close" reaches** and **5 concrete "far" reaches** (1 km segments along the hidden isobath, diverse across `GR4APP12`, `GR3CFQQK` — including reaches where `tension` regresses vs. `naive` — and `US3EC08M`, at most 1 reach per `refcomp` so data-void duplicates on `US3EC08M` do not consume all 5 slots). For each reach, report:
   - Chart, holdout level, `(x, y)` centroid, strip width, nearest interior `SOUNDG` distance, bend angle, and error in metres (`naive` vs. default `tension_s2.5`).
   - A small rendered zoom crop (`gates/158_*.png` or `backlog/glm/tension_study/crops/*.png`) showing visible `l1`/`l2` contours, `SOUNDG`, hidden truth contour, and reconstructed contour.

2. **Q2 — What actually moves the reconstructed isobath?**
   Start from the existing `TensionSurfaceParams` CLI knobs (`--tension-scale`, `--tension-density`, `--tension-max-free`, `--tension-odt`, `--tension-pcg`, `--tension-warm`), **but do not limit yourself to them**:
   - First measure which of the existing knobs meaningfully move the contour (hidden-isobath `recon`/`ref` mean & p95, `turn_deg`, `comps`, `tiny`, Band-5 `SOUNDG` guard) vs. which are inert.
   - If the existing knobs are weak or plateau, explore **any other levers** that control surface construction (e.g., local/adaptive mesh sizing, edge flips/topology, sounding weighting or influence radius, boundary/endpoint treatment, cross-strip profile laws, directional/anisotropic operators, non-linear PDEs, geodesic/natural-neighbor methods, or other clean-room published techniques).

3. **Q3 — Can we move a SPECIFIC bad reach closer to the hidden isobath?**
   Take the **5 concrete "far" reaches** from Q1. For each reach:
   - Diagnose *why* the reconstructed isobath missed the hidden truth (visually + quantitatively).
   - Test both existing parameter changes (locally and globally) **and** any new lever or clean-room method you hypothesize could fix that reach (prototyped fast in Python under `backlog/glm/tension_study/prototypes/` or behind a flag in C++ — always strictly without peeking at the held-out target contour).
   - Report **before vs. after error in metres + side-by-side zoom crop** for each reach: which bad reaches can genuinely be moved closer (`>= 15%` improvement) and by what mechanism, and which ones are fundamentally irreducible without new data?

---

## Execution Rules (Resumable + Creative + Bug-Fixing Autonomy)

1. **Bug-fixing autonomy (mandatory):** If you discover **any** bug along the way that affects the goal — data-preparation issues, benchmark bugs, crashes, broken CLI flags, parser/summarizer errors — **fix it freely and directly in `src/`, `tools/`, or scripts (with a unit test and `ctest` green)** instead of working around it or reporting broken numbers. Document every fix in the report.
2. **Do not stay boxed into existing knobs:** The existing CLI flags are only a starting point. Follow `CLAUDE.md` ("Creative research posture"): search public literature, prototype promising ideas quickly on the concrete bad reaches, and judge by both numbers and visual zoom crops.
3. **Resumable runs:** Checkpoint every run to disk (`backlog/glm/tension_study/run_tension_study.sh` with `FORCE=1` / fresh `runs/` first) so any interruption resumes cleanly (`SKIP ... (done)`). Keep `ulimit -v 6000MB` and per-cell timeouts active.
4. **No git write operations** during an unattended idle run (`git commit`, `git push`, `git reset`, `git checkout`). Leave working tree clean and tested for review.
5. **Concise, concrete report:** Write `backlog/glm/tension_study/REPORT.md` directly answering Q1 (5 close + 5 far reaches with zoom crops), Q2 (what moves the isobath + Band-5 guard), and Q3 (concrete bad-reach movement before/after + recommendation). Every number must match the generated TSVs.

---

## Definition of Done

- [ ] Sweep and reach experiments completed (0 failed cells) and checkpointed under `backlog/glm/tension_study/runs/` (gitignored).
- [ ] `summary_probe.tsv`, `summary_local_oracle.tsv`, `summary_crossband.tsv` generated from the current run.
- [ ] `REPORT.md` updated with concrete answers to Q1 (5 close + 5 far reaches with zoom crops), Q2 (what moves the isobath + Band-5 guard), and Q3 (concrete bad-reach movement before/after + next step recommendation).
- [ ] Any bugs discovered along the way are fixed in code with passing unit tests (`ctest` 100% green, `clang-format-18`, `cppcheck`, `lizard` clean).
