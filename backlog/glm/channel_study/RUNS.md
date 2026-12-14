# What happened to `runs/`

`runs/` held the raw probe dumps of this study: 1.32 GiB of `*.txt`, most of the
directory's size. On 2026-12-14 the dumps were deleted. The logs, `status.tsv`,
`ctest.*` and the patches stay, and `RUNS_MANIFEST.tsv` records every deleted file
with its size and sha256.

## Why the dumps are not needed

1. **Every quoted number is already tracked.** The prose in `REPORT.md` and
   `summary_runs.tsv` carry the conclusions; line 222 of the report says the same
   thing, so the dumps were never the record.
2. **The numbers are declared non-comparable.** `DECISIONS.md` (2026-12-09, the
   typed-wall entry) and the 2026-12-12 #191 entry say tension evidence from
   #158–#170 was measured while wall nodes carried the placeholder zero depth.
   Pre-#191 readings are not to be compared with post-fix ones.
3. **The dumps are regenerable.** `run_corpus.sh` rebuilds every cell from the
   chart data with the same caps and the same cell list. The price of a rerun is
   machine time, not information; what a rerun cannot do is reproduce these exact
   bytes, because the code has moved since HEAD `3055e22`.

## What stays

| kept | size | what it is |
|---|---|---|
| `*.log`, `*.out` | ~2 MB | per-cell launcher logs: command line, wall time, exit status |
| `status.tsv` | small | the resumable cell ledger — which cell ran and how it ended |
| `ctest.log`, `ctest.out` | small | the baseline test run at `3055e22` |
| `snapshots/close.patch` | small | the tree state at close-out |
| `RUNS_MANIFEST.tsv` | 35 KB | every file that was in `runs/`, with size, sha256 and whether it was kept |

So the study's cell list, its timing and its exit statuses survive; only the bulky
per-vertex dumps are gone.

## How to rebuild the dumps

```bash
cmake -S . -B build_rel -DCMAKE_BUILD_TYPE=Release
cmake --build build_rel -j --target naive_worst_probe crossband_bench
bash backlog/glm/channel_study/run_corpus.sh        # TAG=corpus by default
```

Then compare a new snapshot against the recorded tables with
`python3 backlog/glm/channel_study/compare_corpus.py`.

## Caveat

`compare_corpus.py` and any rerun of the summaries read `*.txt`, so the tables in
`REPORT.md` / `summary_runs.tsv` cannot be refreshed without rerunning the cells.
That is deliberate: the tracked TSV is the record, and a refresh costs a rerun.
