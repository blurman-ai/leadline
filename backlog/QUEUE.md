# Queue — current

_Updated: 2026-12-20. The one current queue. Older dated queue documents are in [archive/](archive/)._

Model and direction: [BRIEF §1.1](../BRIEF.md) (2026-12-14) and [DECISIONS](../DECISIONS.md) 2026-12-18 —
free points between the chart's own data by chart-derived laws; a C1 path with a crease at source isobaths;
overshoot governed by geomorphological normals; solver bounds and the clamp are a safety net. The product
default is `tension` (#170/#172) until a replacement passes #161.

## Running — do not touch their files

| Ticket | Who | Where |
|---|---|---|
| #226 landform classifier (multi-session brief) | Devin session | `/home/localadm/flash-prompt-test`, region battery tools |

## Surface — next, by direction

| Ticket | What | Notes |
|---|---|---|
| #238 | Channel axes guide the product surface by default | Author 2026-12-21: detector with known limits beats none; measure rI3 axes in the existing thalweg guidance on the #170 hold-out, then default-on or remove |
| #239 | Opt-in flag audit: promote, delete or justify | Author 2026-12-21: 81 CLI flags, ~60 experimental opt-ins; every flag gets default-on, delete or product-parameter verdict |
| #240 | Straight channel axis with a right-angle turn in deep water on GR4APP12 | Author 2026-12-21: low priority, may be a real channel; check with an independent source |
| #235 | #227 normals against overshoot: what two idle sessions left, and the measurement that remains | Two GLM idle runs of 2026-12-18/19 ended without a verdict; consolidated 2026-12-19. Opt-in `--tension-corridor-cap`, `--tension-empty-pocket-flat`, `--sched-slope-corridor-cap`; tension path near-neutral; QP cap measured 2026-12-20 on the #216 sites: not better (GR4 shape worse, clamps −26 %), no default change; reports in `backlog/glm/227/`, `backlog/glm/235/` |
| #228 | Laws for placing free points between the source data | Absorbs #059, #090, #139; research status 2026-12-19: opt-in modes 0–13, no default change; mode 12 narrow exact-level plateau fix (JP44 CLI PASS), blind holdout mode12/mode0 no aggregate win; mode 11/13 not promoted; C1 prototype arm measured (`C1_ARM.md`) and differs from P1; reports in `backlog/glm/228/` |
| #232 | Relaxation that may change the mesh: forced insertion vs synthesis, accumulated error | Research status 2026-12-19: forced exact-level plateau mode 12 opt-in; separating tests verdict B primary (DDT flips at equal vertex count), A local forced vertex; correction loop improves x-ray but regresses hidden sites (not recommended); reports in `backlog/glm/228/` and `backlog/glm/232/` |
| #229 | C1 path on the existing Clough–Tocher surface, crease at source isobaths | Absorbs #065; normals from #227 |
| #230 | Audit of clamped cotangent weights in the tension solve | Engineering; plane-reproduction test first |
| #231 | Source isobaths as interpolating curves, man-made shapes kept | Experimental flag `--curved-source-isobaths` in master (off by default); open: US3EC08M breaks, hidden-isobath sites, man-made shapes |
| #224 | Remaining #216 QP targets (JP44 `level_mark`, GR3 opt-in regression) | |
| #218 | Soft regime modulation for the local relaxer | Waits on the landform track |

## Landform track (#226 owns it)

#219, #220, #221 (method digest, testbed, sweep), #226 (brief), #233 (retracted 2026-12-20: DRGARE/FAIRWY
are control only; channels from depths/isobaths only), #234 (v12 channel limits, context decoupling, pit
edge cases, non-circular real screen), #236 completed 2026-12-20 (axis-first terrain-only prototype; AU P 0.29/R 0.33/IoU 0.18, pooled
P 0.24/R 0.32/IoU 0.16, no-label 2,005; controls pass, closed basin failure fixed by hump gate;
critic ACCEPT_PARTIAL; not promoted, v12 stays; limits/next checks in ticket/DECISIONS). #237 completed
2026-12-21 (self-review): `DEEP_FRAC` replaced in research by per-section source evidence + CATZOC A1 relief bar
(R2: FAIRWY 1698 0.90, RU5NTL01 axis 9 kept / axis 1 rejected, basin and pit chain 0, no-label 1,681; pooled P 0.15/R 0.28;
flat-pit false axis remains; not promoted, v12 stays). Session 237-2 (multi-role, DeepSeek Flash executors, Qwen critic
ACCEPT_PARTIAL): candidate rC passes closed channel/pit/pit-chain/data-gap classes with equal tune numbers; elongated closed
depressions still emitted (next: topological closedness). Session 237-3 (rD–rJ, class spec + generator batteries): research candidate rI3, final_blind4 0/12 false axes (rC 5/12), real-chart numbers unchanged; P1/P3/P4/P5 partly lost; not promoted. The branch `t/225-chart-signal` holds three
commits not on `master` (paths E/F/G, 2026-12-15) with no ticket file.

## Stage 5 / 6 (unblocked since 2026-12-14, not started)

#173 routing restart (specs: #034 passability, #035 three-mode figure, #037 gate), #174 metrics and article
assets (specs: #038, #039).

## Hygiene

#126 methods registry and verdict lint (absorbs #093), #134 ingest projection error, #192 architecture audit
(items predate 2026-12-14: re-check each against the current model before acting).

## Stale branches and worktrees — for the author to decide

All four bb threads are fully on `master` (0 commits ahead, 2026-12-15): `bb/216-…-thr_k7kf7mkqr7`,
`bb/219-…-thr_yv8b5y5uzk`, `bb/220-…-thr_5upxuqdawg`, `bb/221-…-thr_4hpekij9ey` and their worktrees under
`~/.bb-machines/…/worktrees/` can be removed. `.worktrees/225-chart-signal` (`t/225-chart-signal`) has 3
unmerged commits — keep until the landform track decides.

## Triage of 2026-12-18

Closed as superseded by the 2026-12-14 model: #025, #053, #064, #116, #138, #191. Merged: #059, #090, #139 →
#228; #065 → #229; #093 → #126. Done: #194. Parked in `future/`: #024, #032, #036, #060, #095, #114, #118,
#119, #137, #177. Each moved file carries a one-line reason under its title.
