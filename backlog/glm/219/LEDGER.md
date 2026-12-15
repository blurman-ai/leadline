# LEDGER — #219 continuous chart-only landform regions: literature digest and method shortlist

Scope: research/digest only; no edits to product code (`src/interpolate/local_relax.*`,
`src/interpolate/insert_scheduler.*`, `src/geomorph/*`, `src/cdt.*`) or #220 testbed files.
References: #217 audit, #218 rejected per-face smoothstep baseline, #220 synthetic testbed,
BRIEF §0.1/§1.1, AGENTS.md clean-room constraint 1 (public citation for every method).

## Working steps

1. Read #217/#218/#220/#216 contracts and existing `docs/refs` digests.
2. Compile candidate public literature across the six requested clusters; verify each citation via
   Crossref / arXiv / OpenAlex / public PDF or standard document (`verify_citations.py`,
   `CITATION_LOG.md`).
3. Write `docs/refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md` with:
   operational definition + metrics of a continuous stable region (dispatcher addition 1),
   per-family TIN formulas and soft/nested/asymmetric operators (addition 2),
   "bad looks good" artifact table (addition 3), trade-off shortlist without choosing a winner
   (addition 4), hydrographic vocabulary.
4. Write `backlog/new/221_landform_region_experiment_plan.md` naming scenes, metrics, decision
   numbers and negative controls for one sweep on #220.
5. Run `bash scripts/check.sh`, commit in stages, push `HEAD:master` (no force).

## Pre-registered expectations (before reading/searching in detail)

| ID | Expectation | Why we expect it | Falsified if |
|---|---|---|---|
| E1 | A single global scale/threshold will not separate shelf, slope, channel, pit, bank, basin on all #220 scenes | #217 audit: corner-chain seeds cover <1% faces, corridor fires 4–9%; #218 hand ramps already fragment on real charts | a single fixed-scale unary score with no spatial regularization passes all scene gates |
| E2 | Plain harmonic/screened-Poisson smoothing of a unary score fixes speckle but leaks across channels/walls and cannot encode asymmetric nesting | symmetric Laplacian has no direction/mode coupling; hydrographic digest doc shows asymmetric shoal/channel semantics | symmetric smoothing meets leak, transition-width and nested cross-talk gates |
| E3 | A directed multi-species operator (permeability matrix `K_{r→s}`) is required to represent bank-in-channel vs channel-in-bank differently | author steer 2026-12-15; directed graph Laplacian and asymmetric pair costs exist in public literature | a single scalar field or symmetric multi-label partition separates the nested scene without extra channels / context |
| E4 | Topology (Morse–Smale / persistence / watershed hierarchy) gives clean nesting and component count cheaply, but its binarity/scale threshold is fragile on sparse/coarse charts | P1 facets + sparse contours create spurious critical points; persistence is a global scalar threshold | persistence-weighted soft field passes fragmentation, width and sounding-decimation stability without diffusion smoothing |
| E5 | Anisotropic coherence diffusion + channel-aligned flow accumulation helps continuity along contours/channels but risks closing gaps and merging channel with adjacent slope if the tensor is too strong | Weickert CED is designed to close interrupted lines; #217 shows corridor/flow witnesses over-fire on coarse charts | CED/flow family passes flat-shelf false-ring and channel-vs-slope leakage gates with strong anisotropy |
| E6 | Phase-field / convex Potts relaxation gives the cleanest continuous interface energy and admits directed TV/asymmetric surface-tension matrices, but needs a scale-tied data term or small regions collapse | Modica–Mortola Γ-limit shrinks perimeter when data weight is small; Chambolle–Pock convex multilabel is principled | phase-field passes nested small-bank recall and transition-width gates with one nominal parameter set across scales |

## Search / verification log

See `SEARCH_NOTES.md` (query log, access routes, paywalls) and `CITATION_LOG.md` (per-source
metadata check). Corrections to older project docs found in this pass are recorded there; no older
digest was rewritten.

## Result / conclusion (2026-12-15)

Deliverables written:

- `docs/refs/LANDFORM_REGION_SEGMENTATION_DIGEST.md` (tracked via `git add -f`):
  operational definition + metric battery for "continuous stable region" (with four negative
  controls), chart-only feature layer on P1 TIN, five method families A–E with exact TIN operators,
  soft membership construction, nested/asymmetric coupling operator, #216 dispatcher, failure
  modes, hydrographic vocabulary (IHO S-44/S-101/S-4 + Harris 2014), "bad looks good" artifact
  table, and trade-off shortlist with no elected winner.
- `backlog/new/221_landform_region_experiment_plan.md` (number #221 retained by dispatcher; #216
  follow-ups are #223/#224): one-sweep design for all five families on #220's eight scenes, pre-declared parameter grids, per-scene gate numbers, nested directional
  asymmetry test, artifact census, negative-control assertions, determinism and open questions.
- `backlog/glm/219/verify_citations.py`, `CITATION_LOG.md`, `citation_check_output.txt`:
  55 DOI metadata records verified OK (0 ERR), non-DOI/proceedings/standards verified separately;
  two DOI corrections to older project digests recorded (Cohen-Steiner 2007 and Najman-Schmitt
  1996) without editing old digests.

All scenes/zones/gates are constrained to the product depth band ≤ 50 m
(author rule 2026-12-15; `maxDepth = 50 m`, #082) — no 100 m hidden-isobath scenes or legacy
100 m tables enter #219/#221.

How #219's pre-registered expectations fared (literature-only; #221 must measure them):

| ID | Outcome from literature / provider audit | Status before #221 |
|---|---|---|
| E1 (single global scale will not separate all classes) | Supported by #217 measured sparse chain/over-firing corridor; TPI/geomorphons/curvature all single-scale/threshold-dependent; persistence has global threshold; no public chart-only method found that handles all regimes at one fixed scale | open for #221 measurement |
| E2 (plain harmonic/screened-Poisson fixes speckle but leaks and is symmetric) | Supported structurally: Grady/screened systems use symmetric `L`; no directional mode coupling; leakage/merging risk documented. Screened Poisson is still the useful baseline/diffusion control | open for #221 |
| E3 (directed multi-species `K` needed for nested opposite regimes) | Supported by public ingredients: directed graph Laplacian (Chung 2005), asymmetric pairwise terms in cut energies (Kolmogorov-Zabih 2004), multi-phase surface tensions (Garcke 1999), nested two-filtration containment. No single scalar/symmetric operator exposes `K_{bank->channel} != K_{channel->bank}` | open for #221 (test the contrast explicitly) |
| E4 (topology gives nesting cheaply but fragile on sparse/coarse charts) | Supported: persistence stability exists (Cohen-Steiner 2007) and optimal simplification (Bauer 2012), but P1 facet noise/flat triangles and global persistence threshold create spurious critical points; soft geodesic/persistence field needs an additional local smoother | open for #221 |
| E5 (CED/flow helps continuity but risks gap closure/merging) | Supported: CED is explicitly coherence-enhancing (Weickert 1999) so it can close/merge; TIN/flow accumulation needs flat routing and boundary outlets; #217 corridor over-fires; tidal extraction needs water-level boundary (Fagherazzi 1999) | open for #221 |
| E6 (phase-field clean convex interfaces, risks perimeter collapse/small-region loss) | Supported: Modica-Mortola/Ambrosio-Tortorelli have explicit interface length/eps balance; convex multilabel relaxations exist (Lellmann-Schnorr 2011, Chambolle-Cremers-Pock 2012) and graph cuts give exact/approx counterparts; small nested feature can be erased if data weight is unscaled | open for #221 |

Honest limits of this pass:

- No method was run in #219 (testbed #220 is a separate ticket/thread); all quantitative verdicts
  are deliberately left to #221. The digest marks formulas that are project choices (soft
  geomorphon adaptation, CED diffusivity profile, persistence softmax width) as our adaptation,
  not as published verbatim equations.
- Some cited papers were verified at metadata level only (paywalled or no open PDF); the digest
  flags those and does not quote equations from them as if read verbatim.
- S-4 Ed. 4.9.0 direct PDF fetch was partial/timeout this pass; its claims remain from the
  previously verified `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`. S-44 Ed. 6.1.0 and S-101 FC
  1.1.0 were re-verified verbatim now.
- Older digest DOI mistakes (Cohen-Steiner 2007, Najman-Schmitt 1996) are logged in
  `CITATION_LOG.md` but not edited here (out of #219 Touches).
