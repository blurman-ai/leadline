# 226 — Landform classifier: multi-session research brief

> **Parked 2026-12-21 (product push): channel-axis detector shipped to C++ product in #238; further region-classifier R&D paused during v1 product completion.**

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
`tmp/landform-experiment/battery.tsv` (rows `production_v9`, `f16_rA/rB/rC`, `F17_*`). Research
prototype is **v12** (rA14, 2026-12-19) =
`tmp/landform-experiment/F17/rA14/prototype.py` (restored as `tools/run_battery.py`
default after v13/v14 retraction); **v13** (rA5) and **v14** (rA6) used the invalid
exact-DEPARE channel copy and are withdrawn (control-only rule: DRGARE/FAIRWY are
evaluation truth only, channels from depths and isobaths only); **v11** =
`tmp/landform-experiment/F16/rA/prototype.py` earlier rollback. v1.0/v1.1
records are not a baseline. v12 passed the F17 closed rule and final blind reserve (no new FAIL; reserve
channels EMPTY, so no recall claim); open channel limits and context/pit defects are in `STATUS.md`
(2026-12-19 delta) and ticket #234; fairway/DRGARE real-chart review is #233. Battery v1.2.1, channel
reserve/negative controls, truth scorer and `scripts/research/score_run.py` are the session-2 harness.
Final reserve AU5HIN01/JP34NC8G/NO5D1311 is spent.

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

## Executor setup used in session 2

Devin free `swe-*` executor backends hit account rate limits in F17. The accepted replacement is
`scripts/research/run_executor_opencode.sh`: the same whitelist sandbox and metadata protocol, but
the worker is a non-interactive OpenCode backend in an isolated `OPENCODE_CONFIG_DIR` copy. Long
launches and harness scoring are visible as BB terminals. Do not mix backend families inside one
series when comparing prompt variants; backend identity is part of the run record.

Late in session 2, at author direction, roles run as visible BB child threads:
`bb thread spawn --project proj_p8v33kaz5b --parent-self --environment <scratch copy> --provider
acp-opencode-2 --model <model> --permission-mode full --prompt-file <prompt>`. The working OpenCode
account is provider `acp-opencode-2` (naguala), not `acp-opencode` (primary account exhausted its
weekly Go limit); check quota before spawning. Changing the model on a failed thread does not change
the queued failed turn's retry — start a new turn or spawn a fresh child. Executor model
`opencode-go/deepseek-v4.1-flash`, critic `opencode-go/qwen3.8-flash`. Each role has its own scratch
copy (candidate, open data, definitions, prompt) and no closed battery material; `bb` child threads
have no OS sandbox and no external timeout, so reset the scratch before launch, verify candidate
hashes, keep closed paths out of the scratch/prompt, and schedule an orchestrator stop at the
wall-clock deadline. Findings from session 2: one evolving executor per chosen direction is more
effective than three parallel ones; wait for the critic's report before launching the next executor
and turn its findings into open controls; diagnose a closed-battery failure on open data before
writing the next prompt; pass only per-class PASS/FAIL summary from the closed zone.

## Rules of the loop

- Executors run only via an approved role surface: `scripts/research/run_executor.sh` for Devin,
  `scripts/research/run_executor_opencode.sh` for OpenCode background runs, or a bb child thread in a
  dedicated scratch copy containing only open data (session-2 author direction; record the
  no-OS-sandbox limitation in the ledger).
- results.tsv (runs) and battery.tsv (scores) are written by the harness, never by the agent.
- Every blind-data access: a row in BLIND_ACCESS.md before viewing; a map is spent after
  first use in a decision.
- Project invariants (AGENTS.md): TIN only, never resample real charts, clean contour.

## End of each session — write

- STATUS.md and DECISIONS.md updated so the next session starts without oral context.
- Open defects listed explicitly; nothing claimed solved without the closed battery.
