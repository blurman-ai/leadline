# 226 — Landform classifier: multi-session research brief

Mode: **multi-role research** (docs/RESEARCH_LOOP.md «Research modes»). Claims about transfer
to unseen charts require isolation, two batteries and run series — not self-review.

This is a multi-session brief: context passes only through on-disk artifacts, not conversation
memory. Each session starts by reading and ends by updating them.

## Start of each session — read

1. STATUS.md (classifier state, open defects by priority)
2. docs/RESEARCH_LOOP.md (roles, modes, circularity catalogue)
3. DECISIONS.md entries dated 2026-12-18 (battery v1.1 and what it changed)
4. docs/GEOMORPH_PRINCIPLES.md landform class definitions
5. tmp/landform-experiment/heldout/BLIND_ACCESS.md (blind-data access journal)

## Baseline

Since session 1 (2026-12-18): battery **v1.2** (detrend unit fix) + closed recall scorer
`tools/score_region_truth.py`; run scorer `scripts/research/score_run.py` appends
`tmp/landform-experiment/battery.tsv` (rows `production_v9`, `f16_rA/rB/rC`). Research prototype
**v11** = `tmp/landform-experiment/F16/rA/prototype.py`. v1.0/v1.1 records are not a baseline.

Blind data: all real charts in `tools/run_battery.py` plus gr5qqk01/jp44monc/no5d1211 are spent.
New transfer claims need new held-out data: more closed synthetic instances
(`heldout/fresh/gen_fresh.py`, new seeds, never shown to executors) or real charts not yet
journaled in `BLIND_ACCESS.md`.

## Work items (priority order) — see STATUS.md "#226 session 1" open defects 0–7

0. Closure definition (pooled ring vs ring sectors) — decide, validate on truth, rescore.
1. Bank false-positive components on fresh instances (20; target ≤ 1 per scene).
2. bay_wall channel (fresh median IoU 0.55): per-section flank trimming.
3. `real_enc` regime switch: new detectors must run on both paths.

## Executor setup used in session 1

`tmp/landform-experiment/F16/base/` is a self-contained scratch (prototype, local copies of
training scenes, charts and TSVs, RESULTS.md). Copy it per run, write the prompt like
`F16/prompt.txt` (no closed-battery mechanism, aggregate summary only), launch with
`run_executor.sh --scratch <copy> --runs-dir tmp/landform-experiment`, score with
`score_run.py`. Write the adoption rule into `S226/LEDGER.md` (or a new ledger) before scoring.

## Rules of the loop

- Executors run only via `scripts/research/run_executor.sh`.
- results.tsv (runs) and battery.tsv (scores) are written by the harness, never by the agent.
- Every blind-data access: a row in BLIND_ACCESS.md before viewing; a map is spent after
  first use in a decision.
- Project invariants (AGENTS.md): TIN only, never resample real charts, clean contour.

## End of each session — write

- STATUS.md and DECISIONS.md updated so the next session starts without oral context.
- Open defects listed explicitly; nothing claimed solved without the closed battery.
