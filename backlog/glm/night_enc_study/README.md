# GLM Overnight Idle Study — Text Optics, Viewpoint Selection & Real-ENC Strip Densification (#149 + #150)

This folder is a self-contained, autonomous overnight research & engineering package for GLM.
It is designed for **zero user interaction**: GLM owns the full scientific loop — designing text-only
diagnostic optics ("eyes for the agent"), testing multiple competing hypotheses on real Japanese &
Greek ENC pairs (Usage Band 3/4 vs Usage Band 5 ground truth), recording what each viewpoint reveals
and what remains blind, and converging on the strongest solution that passes every hard veto.

## Isolation

Run inside the dedicated clone:

`/home/localadm/projects/leadline_glm_night_enc` (branch `glm/night-enc-optics`)

- Do **not** edit `/home/localadm/projects/leadline`.
- Real ENC cells (12 Japanese & Greek `.000` files + 9 converted `.chart` files) are available at
  `data/enc/crossband/` (symlinked to the main workspace's `data/enc/crossband/`).
- Python venv with `pyogrio` + `geopandas` + `shapely` + `numpy` is already ready at `/tmp/enc_venv/bin/python`.
- Use the Release build (`build_rel/`) for all real-ENC runs so 20k–50k vertex cells execute in seconds.

## Files

- `TASK.md` — complete runbook: hard vetos, normalized Scorecard objective, text-optics design goals,
  open-ended exploration protocol, and morning deliverables. **Read this first.**
- `PROMPT.txt` — paste-ready overnight launch prompt for GLM.
- `LAB_LOG.md` — live experiment journal updated after every iteration (resumable if interrupted).
- Canonical tickets:
  - `backlog/new/149_enc_ingest_fix_and_crossband_bench.md`
  - `backlog/new/150_strip_refine_real_enc_regression.md`

## Rules of Engagement

- **No questions to the user.** Make reasonable engineering decisions, document them, and test them.
- **No PNG image inspection.** All agent diagnostics must be **text / structured numbers** that can be
  measured, diffed, and driven toward concrete normalized minima/maxima.
- **No `git push` to `master`.** You may keep uncommitted work or commit locally on branch
  `glm/night-enc-optics` only; never push to `origin/master`.
- **Hard project invariants (`CLAUDE.md`):** TIN-only (no depth rasters in pipeline), exact integer
  predicates (`__int128`), no synthetic constrained edges, `originals-exact == 0`, `bracket == 0`,
  determinism, C++2a GCC 8.3 subset, `scripts/lint.sh` clean, full `ctest` green.
