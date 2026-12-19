# #235 measurement report — `--sched-slope-corridor-cap` (#227) × `--sched-slope-target-mode 1` (#232)

Fixed matrix from `PROMPT.md`: A (GR4APP12, hidden 100 m, with answer), B (JP44MONC→JP54MONC,
hidden 10 m, with answer), C (product x-ray, levels ≤ 50 m, GR4APP12 + AU439145). All runs
launched through `run_capped.sh` (6 GB cap, ASLR off). Every heavy run exited 0.
Branch `glm/235-qp-cap`, worktree `.worktrees/glm-235`. This is a one-run-per-cell measurement,
not a series.

Setup notes. The bench commands are the PROMPT's plus `--holdout-plot plot` (redacted as `...` in
LEDGER #216 "Commands used"; without it `iso_quality ... plot` has no file to score). Each A/B
variant was scored twice (light, <0.1 s each): once without `--loops` (quality table) and once
with `--loops` (closed-loop count), because the two modes print disjoint tables.

## A. GR4APP12, hidden isobath 100 m (with answer)

| V | bracket-clamp | recon_br mean/p95, m | recon_un mean | hidden turn (truth) | unexc50 | maxUnexc10 | closed loops |
|-----|----------------------|----------------|---------|--------|----|-------|------|
| def | 4895 (lo 1040 hi 3855) | 93.264 / 242.251 | 126.740 | 13.98° | 2 | 62.35° | 0 |
| cap | 3625 (lo 1105 hi 2520) | 94.079 / 241.576 | 132.857 | 13.15° | 3 | 81.26° | 0 |
| harm | 3303 (lo 949 hi 2354) | 97.253 / 244.491 | 134.409 | 12.71° | 3 | 76.67° | 0 |
| both | 3331 (lo 938 hi 2393) | 98.363 / 247.098 | 139.145 | 12.70° | 3 | 78.57° | 0 |

`def` reproduces the landmarks exactly (clamp 4895, recon_br mean 93.264) and the #216 table
(unexc50 = 2, maxUnexc10 = 62.35°). Verdicts: **cap — not better** (unexc50 3>2, maxUnexc10
81.26>62.35; clamps −26% and recon_br +0.88% are within the rule). **harm — not better**
(unexc50 3>2, maxUnexc10 worse, recon_br +4.28% > 2%). **both — not better** (unexc50 3>2,
maxUnexc10 worse, recon_br +5.47% > 2%).

## B. JP44MONC → JP54MONC, hidden isobath 10 m (with answer)

| V | bracket-clamp | recon_br mean/p95, m | recon_un mean | hidden turn (truth) | unexc50 | maxUnexc10 | closed loops |
|-----|------------------------|----------------|---------|--------|----|-------|------|
| def | 14734 (lo 4257 hi 10477) | 144.375 / 520.758 | 100.500 | 30.04° | 1 | 76.54° | 0 |
| cap | 13436 (lo 3702 hi 9734) | 143.258 / 517.718 | 100.830 | 29.82° | 2 | 54.51° | 0 |
| harm | 12816 (lo 3230 hi 9586) | 140.032 / 502.692 | 101.238 | 30.15° | 1 | 63.21° | 0 |
| both | 12184 (lo 2714 hi 9470) | 140.018 / 502.692 | 101.565 | 30.13° | 1 | 75.93° | 0 |

**Key fact:** `def` does not reproduce the #216 landmark for this pair: unexc50 = 1 and
maxUnexc10 = 76.54° here vs 4 and 180° recorded in #216 (closed loops 0 reproduces). The GR4
landmarks reproduce byte-exactly, so this looks like a scorer/pipeline change since #216 (e.g.
#199/#227/#232-era), not a broken run; the relative verdicts below use this run's own `def`.
Verdicts: **cap — not better** (unexc50 2>1; maxUnexc10 54.51<76.54, clamps −9%, recon_br −0.77%
are within the rule). **harm — better** (all conditions hold: unexc50 1=1, maxUnexc10 63.21<76.54,
clamps 12816<14734, loops 0=0, recon_br −3.0%). **both — better** (unexc50 1=1, maxUnexc10
75.93<76.54 — marginal, clamps 12184<14734, loops 0=0, recon_br −3.0%).

## C. Product x-ray (levels ≤ 50 m), `--worst 3`

| V | unexcused breaks | closed loops | unsupported | level marks | dangling_interior_ends | isobath_on_land | clamp events |
|-----|------|------|----|----|----|----|-------|
| GR4APP12 def | 9498 | 774 | 2 | 2 | 0 | 0 | 5049 (lo 250 hi 4799) |
| GR4APP12 cap | 9498 | 774 | 2 | 2 | 0 | 0 | 4982 (lo 225 hi 4757) |
| AU439145 def | 7932 | 889 | 48 | 41 | 0 | 0 | 1868 (lo 58 hi 1810) |
| AU439145 cap | 7907 | 885 | 46 | 42 | 0 | 0 | 1435 (lo 69 hi 1366) |

The rule's A/B metrics do not exist here; mapped to C as: unexcused breaks ≙ unexc50,
max_unexcused_turn ≙ maxUnexc10 (GR4 173.4° both; AU 174.7° → 176.3°). Verdicts: **GR4 cap —
better** (all counters equal, clamps 4982<5049, invariants 0; a marginal, shape-neutral gain).
**AU cap — not better** (unexcused −25, loops −4, unsupported −2, clamps −23%, but
max_unexcused_turn 176.3°>174.7° violates the "not worse" condition; if max turn is excluded
from the C mapping, this cell is better on every counted metric).

## Answer to the question

On these two frozen sites the corridor cap alone does not improve hidden-isobath shape: it cuts
bracket-clamp events (−9…−26%) at the cost of worse hidden-100 shape on GR4 and one extra unexc50
on JP44, and is shape-neutral on the GR4 product x-ray. Harmonic target mode alone is the only
variant that satisfies the full rule — but only on the JP44 pair (hidden 10 m); on GR4 (hidden
100 m) it is strictly worse. The combination inherits harm's behaviour. Invariants (closed loops,
dangling_interior_ends, isobath_on_land) are 0 everywhere; all C gates stay `ok`/unchanged.

## Failures (with exit codes)

- First A/def bench (22:29, without `--holdout-plot`) produced no scoring input; the follow-up
  `gr4_def_iq` failed rc=1 ("cannot open: plot"). Rerun once with `--holdout-plot plot` added
  (per LEDGER #216); no further repeats.
- `iso_quality --help` rc=1 ("cannot open: --help" — positional file arg); no help output exists.
- Environment incident, no rc: after the first bench, the agent shell lost stdout — the user's
  tmpfs (`/tmp`, `usrquota`) hit its quota (12 GB of it: an unrelated active opencode session).
  Freed own stale >12 h caches (234 MB + 110 MB venvs); writes recovered. No project files or
  other users' data touched. Hidden-isobath turn (truth) column comes from the bench
  `holdout_iso turn_deg` line.

## Next for #235

Do not change defaults on this evidence (single-run, two sites); the one full-rule pass — harm on
JP44 — is worth a wider blind multi-pair check across corpus/holdout.txt pairs with shallow
hidden isobaths, while the cap alone should be re-examined for why it worsens hidden-100 shape
(new spikes near source breaks) before any further tuning.
