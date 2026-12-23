# 252 — Landform-guided surface reconstruction: use validated objects without inventing extrema

- Stage: 4 product surface (surface research)
- Module: INTERPOLATE / GEOMORPH
- Complexity: hard (measurement-first; promotion not assumed)
- Depends on: #118 (expected axes), #251 (bank/pit objects)
- Touches: `src/interpolate/insert_generators.cpp`, `src/interpolate/insert_scheduler.*`, `src/interpolate/tension_surface.*`, `src/interpolate/local_relax_qp.*`, object readers from #118/#251, validation tools/tests
- Relates: #228/#232 (placement laws / mesh correction), #227 (closed-ring experiments), #238 (negative direct-axis-guidance result), #161 (default-change rule), memory `inserted-points-on-elastic`
- Reopens: the Stage-4 landform surface line paused on 2026-12-21, now explicitly reopened by the author on 2026-12-23

## Question

Can validated bank/pit objects and geometry-expected channel axes improve the reconstructed surface — especially in evidence-empty bays — **without** fabricating measured extrema or repeating the measured regression of direct thalweg guidance?

The author wants these objects used, not merely detected. The open research question is the coupling mechanism. Existing measurements warn against a naive answer: #238 axis guidance over-deepened flat bays and worsened hidden-isobath shape, while #228 placement laws did not give an aggregate win. This ticket must therefore measure candidate couplings before any product default changes.

## Required surface semantics

- In an evidence-empty bay the surface should not look like a large artificial flat platform merely because no soundings exist. It should reconstruct a smooth, bracket-respecting continuation of surrounding terrain where geometry supports that continuation.
- Low confidence is not permission for ugly geometry. Conversely, a plausible surface is not evidence; confidence must remain low where support is absent.
- A geometry-expected channel axis may guide placement, anisotropy and continuity. It must not by itself impose a centre-vs-flank depression or a new local depth extremum.
- A source-supported bank/pit extremum may guide amplitude only within its evidence and chart brackets. A geometry-only closed contour or axis cannot supply a target depth.
- Inserted heights remain free degrees of freedom over pinned original vertices; the insertion-relaxation loop, not a direct height write, decides the final surface.

## Candidate coupling mechanisms to compare

At minimum compare these as separable ablations:

1. **geometry-only placement control** — insertion candidates along axes/object interiors/rings, with matched budget and no feature-specific height target;
2. **orientation/anisotropy control** — smoothing/relaxation conductance aligned along the object axis or ring tangent, again without a height target;
3. **evidence-anchored extremum control** — only `SourceExtremum` bank/pit objects may influence target amplitude, through relaxation/bracket-aware priors;
4. **bay continuation control** — smooth regional slope continuation into an evidence-empty embayment using surrounding contours/coastline/DEPARE bracket, with and without the expected-axis geometry.

Every candidate needs a matched plain-insertion control so mesh-density effects are not mistaken for geomorphological evidence.

## Measurement plan

- Synthetic inverse-with-answer scenes: evidence-empty bay, channel entering a bay, forked inlet, bank/pit with sparse soundings, closed ring with no sounding.
- Existing hidden-isobath and hidden-depth validation on real-chart fixtures; include the charts where direct axis guidance previously regressed (`US3EC08M` flat-bay behaviour, `JP44MONC` / `GR4APP12` crossband cases where available).
- Metrics: hidden-isobath shape/position, hidden-depth RMSE as guard, worst-site visual defects, bracket violations, exact original reproduction, isobath-on-land and dangling-end invariants.
- Routing/UKC is not the success metric for this ticket; surface reconstruction quality is.

## Work split

1. Build the measurement harness and matched-control runner before changing the solver.
2. Implement the smallest coupling candidate behind a research-only flag; measure; record negative as well as positive results.
3. Add the next candidate only if the previous failure mechanism is understood. Do not stack knobs to force a win.
4. If no candidate wins blind holdout, remove the experimental flag/path and record the negative verdict. If one wins, follow #161: blind holdout report, dated `DECISIONS.md` entry, old/new defaults and rollback condition.

## Definition of Done

- [ ] A reproducible harness reports object-guided versus matched-control results on the synthetic and real validation sets.
- [ ] Evidence-empty bay cases no longer rely on “no data therefore flat” as the only outcome; any improvement is quantified rather than asserted.
- [ ] Geometry-expected axes demonstrably do not create unsupported local depth extrema in negative controls.
- [ ] Source-extremum bank/pit guidance, if retained, is bracket-respecting and improves or does not harm hidden truth.
- [ ] Either a measured promotion decision is written under #161, or the negative result and removed experimental path are recorded here.
- [ ] Visual gates show worst sites before/after, not only aggregate tables.
- [ ] `ctest` green; `scripts/lint.sh` clean for touched files.

## Do NOT

No direct axis-depth writing, no unconditional carving, no fixed inserted heights. No use of geometry-only evidence as measured depth. No per-chart parameter tuning. No default change from synthetic wins alone.
