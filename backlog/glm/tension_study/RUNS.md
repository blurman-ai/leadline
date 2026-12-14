# What happened to `runs/`

`runs/` held the raw probe dumps of this study: 1.71 GiB of `*.txt` (probe cells
under `runs/probe/`, the Q3 grid under `runs/q3/`). On 2026-12-14 the dumps were
deleted. Logs, `*.out`, `*.stdout` stay, and `RUNS_MANIFEST.tsv` records every
deleted file with its size and sha256.

## Why the dumps are not needed

1. **The tables are already tracked.** `summarize_tension_study.py` wrote
   `summary_probe.tsv`, `summary_crossband.tsv`, `summary_local_oracle.tsv` and the
   auto-generated tables inside `REPORT.md`. Those are the record; the dumps were
   only their input.
2. **The numbers are declared non-comparable.** `DECISIONS.md` (2026-12-09, the
   typed-wall entry) and the 2026-12-12 #191 entry say tension evidence from
   #158–#170 was measured while wall nodes carried the placeholder zero depth, and
   must not be compared with post-fix numbers. #200 also changes the solver, so the
   next comparison is against fresh runs either way.
3. **The dumps are regenerable.** `run_tension_study.sh` reruns every cell with the
   same caps; `RUNS_MANIFEST.tsv` says which cells existed.
4. Nothing outside this directory depended on the dumps. `flat_floors/REPORT.md`
   cites the runaway-memory defect note, not a dump.

## What stays

| kept | what it is |
|---|---|
| `*.log`, `*.out`, `*.stdout` | per-cell launcher logs: command line, wall time, exit status |
| `RUNS_MANIFEST.tsv` | every file that was in `runs/`, with size, sha256 and whether it was kept |

## How to rebuild the dumps

```bash
cmake -S . -B build_rel -DCMAKE_BUILD_TYPE=Release
cmake --build build_rel -j --target naive_worst_probe crossband_bench
bash backlog/glm/tension_study/run_tension_study.sh     # PHASES="1 2 3" by default
python3 backlog/glm/tension_study/summarize_tension_study.py
```

## Caveat

The summarizer pairs each `*.log` with a `*.txt` of the same stem, so the tables in
`REPORT.md` and the `summary_*.tsv` files cannot be refreshed without rerunning the
cells. That is deliberate: the tracked TSV is the record, and a refresh costs a
rerun.
