# 217 — Local regime classifier for relaxation: audit of #142/#143 and soft morphological regime features

**Status:** completed 2026-12-15 → audit tool/raw/tables in `backlog/glm/217/`; measured findings in
`backlog/glm/217/LEDGER.md`; design handoff `backlog/new/218_soft_regime_modulation_for_local_relaxer.md`.
No changes to `src/interpolate/local_relax.*` / `insert_scheduler.*`.

- Stage: 4 product surface (design/research; no changes to `src/interpolate/local_relax.*` or
  `src/interpolate/insert_scheduler.*`, owned by `#216`)
- Size: one agent-day
- Depends on: `#142`, `#143`, `#205`, `#214`, `#215`; coordinates with `#216`
- Produces: `backlog/glm/217/` audit tool/artifacts and `backlog/new/218_soft_regime_modulation_for_local_relaxer.md`
- Filed: 2026-12-15

## Why (moving BRIEF §0.1 / §1.1 forward)

One relaxation parameter set does not transfer across charts or even inside one chart
(`#201`, `#205`, `#212`, `#213`, `#215`): flat sounded shelves (`JP44`), regular linear slopes
(`trench_80`), curved basins/bends (`GR3`, `GR4`), and channels/cuts (`v1`, `v2`, harbour
channels) need different local tension, slope-target weight and anisotropy. The repository
already contains `#142` cross-profile channel recognition and `#143` sum-rule membership
fusion, but they are lab-only and their behaviour on real charts is not audited. Before wiring
soft local regimes into `#216`'s `LocalRelaxer`, measure what the existing recognizers actually
find and prove that four source-chart-only local features separate the four regimes.

## Deliverables

1. **Real-chart audit of #142/#143** over `GR4APP12`, `GR3CFQQK`, `JP44MONC`, `AU439145`,
   `US3EC08M`, `NO3B1208`, `JP34NC8G`, `trench_80`, `v1`, `v2`: census of `classifyAll`,
   `persistentNetwork`, `contourSkeleton`/`pruneSkeletonComponents`/`thalwegOnFlats`,
   `floodFlatClass`/`pitPockets`, `#142` chains and `#143` sum-rule fusion; failure modes
   (flat-triangle gradient collapse `#127b`, scale mismatch, network veto).
2. **Four source-chart-only local regime features** measured on the control zones:
   - local strip width `w` and steepness `Δz / w`;
   - bounding-contour curvature / parallelism (`bend_lo`, `bend_hi`, `parallel`);
   - interior sounding density, planarity and deviation from the contour-chord P1 surface;
   - soft channel witness (`m_channel ∈ [0, 1]` from `#142/#143`), channel axis orientation,
     distance to wall/coast.
   A separability table over the four regimes without fitting to any held-out answer.
3. **Engineering design `#218`** (`backlog/new/218_soft_regime_modulation_for_local_relaxer.md`):
   exact continuous mapping `(m_shelf, m_slope_linear, m_basin_curved, m_channel) ∈ [0,1]^4`
   to `#216` `LocalRelaxer` coefficients (`L_t(x)`, contour slope-target weight, along-axis
   anisotropy, P1 pull), plus the L2 production wiring plan for `#142/#143`.

## Check soundings (Промер)

- `backlog/glm/217/run_audit.sh` builds and runs `regime_audit.cpp` on the frozen charts.
- Raw whole-chart `AUDIT` lines and zone `SAMPLE` rows in `backlog/glm/217/audit_raw.txt`.
- `python3 backlog/glm/217/summarize.py` writes `backlog/glm/217/tables.md` with the audit
  census, feature quantiles per control zone, and regime-membership separability.
- Determinism: repeat run on one chart diffed byte-identical.

## Done when

- Audit tool committed under `backlog/glm/217/`, runs reproducibly, raw output + summary table
  committed.
- `backlog/glm/217/LEDGER.md` records measured findings and the design rationale.
- `#218` design ticket committed; `#217` closed into `backlog/completed/`.
- `bash scripts/check.sh` green; no changes to `src/interpolate/local_relax.*` or
  `src/interpolate/insert_scheduler.*`.


## Closure (2026-12-15)

- Audit on all 10 frozen scenes (`GR4APP12`, `GR3CFQQK`, `JP44MONC`, `AU439145`, `US3EC08M`,
  `NO3B1208`, `JP34NC8G`, `trench_80`, `v1`, `v2`) run with `backlog/glm/217/run_audit.sh`;
  numbers in `backlog/glm/217/audit_raw.txt` and summary in `backlog/glm/217/tables.md`.
- Honest #142/#143 outcome: `classifyAll` Channel == network marks everywhere (corridor-only
  Channel is vetoed); #142 chains are accurate on v2/v1 but cover < 1 % of faces on most real
  charts and fail seeding on `trench_80` (0/41) and `US3EC08M` (6/1431); #143 fusion calibrated
  on v2 floods 4–9 % Channel on coarse real charts at best cell because the corridor witness has
  no real-chart floor. Skeleton/thalweg is dominated by inter-contour medial strips and component
  pruning removes almost nothing.
- Four source-chart-only features separate shelf/linear/curved/channel on control zones
  (`tables.md` §2–§3; 100 % shelf on JP44, 86 % linear on trench_80, 72 % curved on GR4, 64 % on
  GR3 depression, 100 % channel on v2/v1 channel-positive rows); residual overlaps recorded.
- `#218` specifies continuous membership ramps, `L_t`/slope/P1-pull/directional-curvature maps,
  and the gated L2 production plan for #142/#143.
