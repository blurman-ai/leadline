# 219 — Continuous chart-only landform regions: literature digest and method shortlist

> **Closed 2026-12-21 as done (landed 2026-12-15, `9aec2ac`/`4c88c2c`: `docs/refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md` and `backlog/glm/219/`).**

- Stage: 4 product surface (GEOMORPH research; no product code)
- Size: one agent-day
- Depends on: `#217` audit (`backlog/glm/217/LEDGER.md`), `#218` design (read as a rejected baseline),
  `docs/refs/TERRAIN_MORPHOMETRY_FLOW_DIGEST.md`, `docs/refs/HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`
- Filed: 2026-12-15 (author steer, dispatcher)

## Why

`#217`/`#218` classify a face from scalar local features with hand-set smoothstep ramps: on real
charts this fragments into isolated faces, ties the channel to `#142`/`#143` witnesses that cover
<1 % of faces, and fixes constants before any measurement. The author's direction (2026-12-15):
first learn to classify slopes, channels, depressions/pits, banks, bays and walls as continuous
stable regions, then couple the regimes by two-way diffusion whose permeability depends on which
regime penetrates which (a bank inside a channel is not a channel inside a bank). Build the fields
from dispatchers and weights, without conditional branches.

## Deliverables

1. **Public-literature digest** `docs/refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md` (tracked; add
   with `git add -f`, `docs/refs/` is gitignored). For each method: what it computes, the inputs it
   needs (must state whether it runs on chart-only contours + soundings + walls + product P1 mesh),
   how it produces continuous soft memberships rather than binary labels, how it handles nested or
   overlapping landforms and asymmetric interfaces, and its failure mode on sparse/coarse charts.
   Cover at least:
   - point/landform pattern classifiers: geomorphons (Jasiewicz & Stepiński 2013), multi-scale
     TPI/BPI (Weiss 2001; Lundblad et al. 2006; Wilson et al. 2007), profile/plan curvature
     landform elements;
   - region/topology segmentation: Morse–Smale complex and persistence-based merging, watershed
     with persistence/attribute merging, region growing on meshes;
   - smooth/soft segmentation on graphs and meshes: random-walker / Laplacian label propagation
     (Grady 2006; Zhou et al. 2004), graph cuts and convex multilabel relaxation (Potts/phase-field
     Modica–Mortola, Chambolle–Pock), screened-Poisson / harmonic regularization of label fields;
   - anisotropic / directional operators: coherence-enhancing diffusion (Weickert 1998), structure
     tensor, channel-aligned flow accumulation on TIN, tidal/thalweg extraction;
   - hydrographic feature vocabulary and definitions (IHO S-4/S-101 terms, Harris et al. 2014
     seafloor geomorphic features) so the class list is named correctly.
   Verify every citation by fetching its public metadata (arXiv/DOI/Crossref). No non-public method
   may enter the shortlist; mark any candidate that only exists behind a paywall you cannot check.

2. **Method shortlist** (3–5 families) with exact math on our P1 TIN: feature fields, operator
   (Laplacian/diffusion/phase-field), soft membership construction, dispatcher weights into the
   `#216` relaxation coefficients, and the representation of cross-regime penetration (symmetric
   vs directed coupling matrix / multi-phase surface tensions). Name concrete new files and
   functions; product default stays frozen (`#161`).

3. **Design ticket** `backlog/new/221_landform_region_experiment_plan.md` for the prototype sweep on
   the synthetic testbed from `#220`, naming which candidate is tried against which scene and which
   number decides it.

## Boundaries

- No product code, no edits to `src/interpolate/local_relax.*`, `src/interpolate/insert_scheduler.*`,
  `src/geomorph/*`, `src/cdt.*`.
- Work artifacts under `backlog/glm/219/` (search notes, citation verification log, LEDGER).

## Check soundings (Промер)

- Each shortlisted method has a verified public citation and a concrete TIN formula in the digest.
- `backlog/new/221_*` names scenes, metrics and decision numbers.
- `bash scripts/check.sh` green; `git push origin HEAD:master` without `--force`.
