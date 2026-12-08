# 179 — Visual system: light chart-table theme, perceptual depth ramp, multidirectional relief, S-52-like shades

- Stage: web
- Module: VIEWER / DOCS
- Complexity: medium — new tokens + shaders; depthColor() in viewer.js (HSL ramp) to be replaced
- Depends on: —
- Blocks: #178
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: web/tokens/ (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Reopened: 2026-12-08 (audit)

> **Frozen 2026-12-09 (author, #192):** the external-user web product waits until Stage 4 closes and Stage 5 delivers its figure. Merged code stays as is; do not start or extend this ticket.

## Reopened 2026-12-08 (audit)

Waiting for the author's preferred visual pick; a ticket with that decision pending is not completed. The variants are:

- continuous cmocean `deep`: `gates/179_visual_system/179_after_gr3cfqqk_rc22.png`, `gates/179_visual_system/179_after_gr4app12_rc22.png`, `gates/179_visual_system/179_after_us5ny1cm.png`;
- S-52-like discrete bands: `gates/179_visual_system/179_after_gr3cfqqk_rc22_s52.png`, `gates/179_visual_system/179_after_gr4app12_rc22_s52.png`, `gates/179_visual_system/179_after_us5ny1cm_s52.png`.

The token package and capture harness are merged; only the author pick and any resulting product choice remain.

## Goal
A production-grade look: light paper-like canvas, perceptually uniform depth ramp, soft multidirectional relief shading, chart-convention typography for soundings and contour labels, confidence hatching, and an optional ECDIS-like 4-shade mode driven by draft/safety contour.

## Why (evidence)
The current viewer uses a dark `#11151c` background and an HSL ramp (`setHSL(0.58 − 0.45(1−t), …)`) which is not perceptually uniform (Thyng et al. 2016, *Oceanography* 29(3)). Mariners read depth by S-52 shades (shallow dark blue → light blue → grey → white, safety contour emphasised). Multidirectional hillshade reduces over-exposed and black areas (Esri, Imhof-inspired).

## Scope
- Lives in `web/tokens/` (its own package, consumed by #178): design tokens (light + dark-for-projector); colour ramp from a public perceptually uniform map (cmocean `deep`, MIT).
- Relief: multidirectional shading in the fragment shader from TIN normals (display only, no grid).
- Typography: italic numerals for soundings, inline contour labels along paths, tabular figures in panels.
- Confidence hatching is built against a mock `_CONFIDENCE` attribute; real data arrives with #171.
- S-52-like mode: shallow/safety/deep contour inputs; safety contour drawn bold; tie to #173 draft.

## Definition of Done
- [x] Before/after screenshots on the three presets captured and inspected.
- [ ] Author picks the preferred visual result — **pending human decision**; no substitute choice was invented.
- [x] Tokens documented in `docs/VISUAL_SYSTEM.md`.

Gate directory (gitignored PNGs, regenerable): `gates/179_visual_system/`. Each preset has before, continuous-ramp after, and S-52-like after captures:

- `179_before_gr3cfqqk_rc22.png`, `179_after_gr3cfqqk_rc22.png`, `179_after_gr3cfqqk_rc22_s52.png`
- `179_before_gr4app12_rc22.png`, `179_after_gr4app12_rc22.png`, `179_after_gr4app12_rc22_s52.png`
- `179_before_us5ny1cm.png`, `179_after_us5ny1cm.png`, `179_after_us5ny1cm_s52.png`

## How it works
`web/tokens/` is the `@leadline/visual-tokens` ES-module package. `src/tokens.js` is the source of truth for light/projector colors, cmocean control samples, typography, relief weights, confidence hatching, and S-52-like thresholds. `src/visual-system.js` exposes deterministic helpers plus the vertex/fragment shader strings. The fragment shader applies either the continuous linear-space vertex color or crisp per-fragment S-52-like bands, then weighted six-direction diffuse relief from TIN normals, then screen-space confidence hatching.

`preview/` is a tokenized proof harness that consumes JSON exported by the existing C++ `tension_viewer_recompute`; it does not replace the production viewer and does not calculate pipeline geometry. `scripts/capture-previews.mjs` regenerates those JSON scene files, serves the repository locally, and captures the existing viewer plus the tokenized preview in headless Chromium.

The embedded cmocean ramp is MIT-licensed; attribution is exported as `cmoceanDeepNotice`, and the full permission text is in `web/tokens/LICENSE-cmocean.txt`. The relief shader is an independent implementation of the public multidirectional/Imhof-inspired display principle, not Esri's raster algorithm. The S-52-like mode is advisory display symbology, not certified ECDIS output.

## What controls it
- Colors/theme: `tokens.color.light`, `tokens.color.projector`, `tokens.color.s52Day`.
- Continuous ramp: `tokens.color.depthRampDeep`; helpers `sampleDepthRamp`, `depthColor01`.
- Relief: `tokens.relief.azimuthsDeg`, `weights`, `altitudeDeg`, `ambient`, `strength`.
- Typography: `tokens.typography`; generated CSS in `styles/tokens.css` and component classes in `styles/chart-table.css`.
- Confidence: `tokens.confidence`; surface vertex attribute `_CONFIDENCE` in `[0,1]`.
- S-52-like mode: `tokens.s52`; `s52Settings` defaults safety contour to draft + under-keel clearance; `resolveSafetyContour` implements next-deeper fallback.
- Capture environment: `CHROME`, `BUILD_DIR`, `OUT_DIR` for `npm run capture`.

## What it connects to
- `#178` consumes the package in the production viewer.
- `#171` replaces the deterministic mock `_CONFIDENCE` fill with product confidence; existing `_CONFIDENCE` is preserved by `withMockConfidence`.
- `#173` can supply draft/under-keel-clearance inputs to `s52Settings`.
- `tools/viewer/presets.json` supplies the three capture presets; `build/debug/tension_viewer_recompute` exports their scenes.
- Documentation and citations: `docs/VISUAL_SYSTEM.md`, `DECISIONS.md` entry 2026-12-08, `THIRD_PARTY.md` cmocean row.

## Diagnostics
Run:

```
(cd web/tokens && npm test)
cmake --build build/debug -- -j4
(cd web/tokens && npm run capture)
```

Checks performed for closure: `npm test` passed 8/8; Debug configure/build completed; `(cd build/debug && ctest --output-on-failure)` passed 2/2; all nine final captures were regenerated with software WebGL enabled and visually inspected as a contact sheet.

If a capture is blank, inspect Chromium WebGL support first. The capture script needs `--enable-unsafe-swiftshader` on current Chromium because automatic software-WebGL fallback is deprecated. If S-52 colors are continuous, the material is missing `uUseS52=1`, `s52UniformValues`, or the scalar `depth` geometry attribute. If hatching is absent, inspect `_CONFIDENCE` length/range and `_CONFIDENCE_PROVENANCE`. Detailed consumer diagnostics are in `docs/VISUAL_SYSTEM.md`.

## Rules
Work in branch `t/179-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
