# DEFECT + INCIDENT: runaway memory (25–26 GB) on a synthetic closed-ring flat; two OOM kills

Author of the incident: the overnight run itself (2026-12-07). Both processes ran WITHOUT a memory cap,
violating IDLE_TASK.md rule 2 ("caps on EVERY binary invocation ... Never run uncapped processes").

## Kernel log (journalctl -k)

```
Dec 07 21:38:26 ... Out of memory: Killed process 1145275 (scratch_gate_pr) total-vm:33561836kB anon-rss:26041540kB
Dec 07 23:45:52 ... Out of memory: Killed process 1229903 (leadline_tests) total-vm:33620724kB anon-rss:25462228kB
```

1. `scratch_gate_probe` — a throwaway binary in /tmp built to develop the gate unit test. Run directly.
2. `leadline_tests` — the test binary rebuilt with the new (unverified) test
   `tension_surface_thalweg_corridor_gate`, run directly. The user interrupted this command; it had
   already started and was OOM-killed seconds later.

Both are `global_oom` kills: the kernel could have chosen any process on the machine.

## Trigger geometry (shared by both)

Synthetic chart, scale 1: a closed 30 m contour ring (3000 m long, 100–1200 m wide) inside a 20 m outer
rectangle (4000 × 2200 m), interior soundings 30 / 30 / 35 m, `thalwegWeight = 1.0`. The earlier
two-parallel-contours variant of the same probe completed normally (6 configurations).

Not determined: which call grows (the unit test's FIRST call has `thalwegWeight = 0`, i.e. none of the
study's code runs there — so the defect may be in pre-existing pipeline code on this geometry), and
whether the growth is an unbounded loop or a single huge allocation.

Not affected: every real-chart run of the study stayed below 0.6 GB RSS.

## What was done

- The test was removed from `tests/tension_surface_test.cpp` (file restored to HEAD content, verified);
  its body is kept as `prototypes/pending_thalweg_corridor_gate_test.cpp.txt` — NOT compiled, NOT verified.
- The hazardous rebuilt binary `build_rel/leadline_tests` was deleted (it is rebuilt from the restored
  sources by any ordinary build) and the /tmp scratch binaries were deleted.

## How to investigate safely

Run ONLY through the capped launcher, e.g.
`bash backlog/glm/channel_study/run_capped.sh -m 2048 -t 120 -n ring/1 -- ./ring_probe` — under
`ulimit -v` the runaway becomes a `std::bad_alloc` / abort instead of an OOM kill. Bisect the calls
(no-thalweg surface first), then the stages (`buildTensionSurface` -> mesh preparation ->
`solveTensionSurface`).
