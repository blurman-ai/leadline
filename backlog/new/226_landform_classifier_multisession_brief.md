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

Battery **v1.1** (tools/verify_morph.py + tools/run_battery.py; mutation set
tools/test_battery_mutations.py, 11/11). v1.0 records are not a valid baseline: under v1.1 the
production classifier shows a different picture (gr5qqk08 channel FAIL, partly INSUFFICIENT) —
recorded in DECISIONS.md 2026-12-18.

## Work items (priority order, from STATUS.md)

1. Bank on jp54 charts (closure FAIL jp54nc8j/jp54nc8h).
2. Recall catastrophe pit/bank on compound_reach/forked_inlet (large morphological regions;
   where signal is under TIN noise — prove by noise measurement and record the ceiling).
3. bay_wall_channel channel (wall-bounded corridor detector, unproven).

## Rules of the loop

- Executors run only via `scripts/research/run_executor.sh`.
- results.tsv is written by the harness, never by the agent.
- Every blind-data access: a row in BLIND_ACCESS.md before viewing; a map is spent after
  first use in a decision.
- Project invariants (AGENTS.md): TIN only, never resample real charts, clean contour.

## End of each session — write

- STATUS.md and DECISIONS.md updated so the next session starts without oral context.
- Open defects listed explicitly; nothing claimed solved without the closed battery.
