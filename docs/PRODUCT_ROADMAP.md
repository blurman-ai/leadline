# PRODUCT_ROADMAP — from Stage 4 to a web product

_Filed 2026-12-08 after an audit of the week 2026-11-30 … 2026-12-07 (74 commits, +55k / −7.6k lines). Decision 2026-12-08: the web product is for external users._
Scope and stage definitions stay in [ROADMAP.md](ROADMAP.md) and [BRIEF.md](../BRIEF.md); this file orders
the work that remains to reach the two project goals and then a web product. Tickets #161–#187 are in `backlog/new/`.

## Where the goals stand

| Goal (BRIEF §0) | Done | Missing |
|---|---|---|
| 1a. Output passes through the chart unchanged | Exact predicates, one-to-one S-57 ingest, invariants (originals moved 0, bracket 0, dangling 0, on-land 0) | — |
| 1b. Looks closer to a hydrographer than triangulate-and-slice | Tension surface (#158/#159) is a strong candidate on a 5-chart probe | Not gated on the corpus, not the default, not reachable from `densify` (#161, #170) |
| Uncertainty is a built-in property (§0.5) | Confidence model exists (`geomorph/confidence`) | Not in the product's outputs (#171) |
| Stage 4 closed | Many experimental gates | Headline gate (#172) |
| Stage 5 routing figure (market claim) | Ticket specs 034–037 from 2026-06 | Nothing in `src/routing/` (#173) |
| 2. The story | TIMELOG, JOURNEY (3.2k lines) | Metrics table, time log gaps, article assets (#174) |

## Milestones (one executor + agent; weeks are working weeks)

**M0 — Stabilise (1 week).** #166 docs drift + README · #168 WIP triage · #163 labs out of the default
build · #164 gate manifest · #169 Release warnings/CI · #165 viewer server fixes.
_Exit:_ cold-start agent reads correct state; default build ≥3× faster; gate trail public.

**M1 — Product surface v1 (2 weeks).** #161 surface registry + frozen default · #162 parameter schema ·
#167 corpus split + CIs · #170 tension gate and decision · #171 confidence in outputs · #172 Stage-4 headline.
_Exit:_ Stage 4 closed with an accepted image; one product default chosen by a hold-out measurement.

**M2 — Stage 5 (2 weeks).** #173 (034 passability, route on TIN, 035/037 three-mode figure; 036 optional).
_Exit:_ the three-mode panel with confidence visible in mode 3.

**M3 — Stage 6 + article (1–2 weeks).** #174.
_Exit:_ article draft whose figures regenerate from `scripts/regen_gates.sh`.

**M4 — Closed web alpha for design partners (5–6 weeks).** #175 compute API · #176 binary transport ·
#179 visual system · #178 web client · #181 accounts/projects · #182 isolation, quotas, sandbox ·
#184 deploy/observability/backups · #183 data licences + terms · #187 design partners.
_Exit:_ 3–5 external partners sign in, open a cleared sample or their own public-data area, change
parameters, compare to naive, export a captioned figure; no cross-account access (tested).

**M5 — Public beta (≈4 weeks).** #177 S-57 upload (sandboxed) · #185 onboarding, gallery, embeddable
figures · #186 versioned runs · #180 interop exports.
_Exit:_ a stranger reaches a first result in < 5 min; saved runs survive upgrades; disclaimer in every output.
Bonus for the article: gallery permalinks and live embeds (#185).

Execution is parallel: see [backlog/LAUNCH_2026-12-08.md](../backlog/LAUNCH_2026-12-08.md) for waves,
dependencies and file ownership. Web tickets start right after #161/#162, in parallel with Stage 5.

**Research track (parallel, capped at ~20% of time):** inserted-height source (channels/thalweg 083,
lines-first follow-ups), DEPARE gap real-vs-coded (032), P9 river-corridor detector. Promotions only
through #167's rule.

## Rules that keep this from churning
1. The product default changes only with a hold-out gate report + DECISIONS entry (#161, #167).
2. WIP ≤ 3 (#168).
3. Every milestone ends with an image in `gates/MANIFEST.md` and an updated STATUS.
