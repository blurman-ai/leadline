# VISUAL_SYSTEM.md — chart-table visual system

Audience: the implementer of `#178` and anyone replacing the current viewer styling. Use this document to wire `web/tokens/` without re-deriving the display contract.

`@leadline/visual-tokens` is a display-only package. It must not calculate pipeline geometry, move chart vertices, rasterize the TIN, or turn the advisory reconstruction into a navigation product.

## Use from `#178`

```js
import {
  contourLabelPlacements,
  depthColor01,
  reliefUniformValues,
  s52Settings,
  s52UniformValues,
  surfaceFragmentShader,
  surfaceVertexShader,
  tokens,
  withMockConfidence,
} from '@leadline/visual-tokens';
```

- Use `surfaceVertexShader` + `surfaceFragmentShader` for bathymetric TIN surfaces. Required geometry attributes are three.js `position`, `color`, `normal`, plus scalar `confidence` and scalar `depth`.
- Merge `reliefUniformValues(theme)` with `s52UniformValues(settings)` when constructing the `ShaderMaterial`. Set `uUseS52` to `0` for the continuous ramp or `1` for S-52-like bands.
- Supply vertex colors in linear color space (`srgbToLinear01`) or use the shader-side S-52 colors. The shader includes three.js `colorspace_fragment`.
- Use `tokens.color.light` for the normal chart-table theme and `tokens.color.projector` for a dark projector theme. Do not invent one-off colors in the viewer.
- Import `styles/tokens.css` for CSS custom properties and `styles/chart-table.css` for panel, legend, sounding-label, contour-label, and hatch-swatch classes.

## What the tokens control

| token group | controls |
|---|---|
| `tokens.color.light` / `projector` | paper canvas, ink, hairlines, coastline, source contours, synthetic/naive/truth overlays, soundings, warning text, hatch color, safety-contour color |
| `tokens.color.depthRampDeep` | 17 control samples of the continuous depth ramp; `0` is shallow, `1` is deep |
| `tokens.color.s52Day` | advisory day-mode four-shade bands plus intertidal |
| `tokens.typography` | sans UI type, serif sounding numerals, monospace/tabular numerals in panels, font sizes and weights |
| `tokens.relief` | six illumination azimuths, weights, altitude, ambient term, and relief strength |
| `tokens.confidence` | low-confidence threshold, screen-space hatch spacing, maximum hatch opacity |
| `tokens.s52` | default draft, under-keel clearance, shallow/deep contour defaults, contour line widths |

`npm run build` in `web/tokens` regenerates `styles/tokens.css` from `src/tokens.js`. A unit test fails if the generated file on disk drifts from the tokens.

## Depth ramp

The continuous ramp is cmocean `deep`, embedded as 17 control samples from the public 256-entry table. `sampleDepthRamp(t)` clamps outside values and linearly interpolates RGB control samples; `depthColor01(depth,min,max)` maps a depth range onto it.

Attribution is exported as `cmoceanDeepNotice`: “cmocean deep — MIT License, copyright (c) 2015 Kristen M. Thyng”. The full permission text is in `web/tokens/LICENSE-cmocean.txt`; keep both with products or documentation that redistribute the embedded ramp. Citation: Thyng, K. M., Greene, C. A., Hetland, R. D., Zimmerle, H. M., & DiMarco, S. F. (2016). “True colors of oceanography.” *Oceanography* 29(3):9–13, DOI `10.5670/oceanog.2016.66`.

## Relief shading

`reliefShaderChunk` implements weighted diffuse illumination from six directions over TIN normals. It is display-only shading over the already-built TIN, not terrain logic and not a raster hillshade. The independent implementation is informed by the public cartographic principle of multidirectional relief shading associated with Imhof-style shading and Esri's published descriptions; it does not reproduce a proprietary Esri raster algorithm.

The upward-facing normal is selected for two-sided meshes. Relief is clamped to at most `1.25` so shading cannot bleach the paper canvas into uncontrolled highlights. Change only the token values; do not add light directions in consumer code.

## Typography and labels

- Sounding numerals use the italic serif `.ll-sounding-label` style and the `tokens.typography.sounding` stack.
- Contour labels use `.ll-contour-label`; `contourLabelPlacements(segments, options)` returns deterministic `{text,x,y,depth,angleRad}` placements tangent to source contour segments. Use `maxLabels`, `minLengthM`, and `minSeparationM` to fit the scene scale instead of hand-filtering in the viewer.
- Panels and measurements use `.ll-numeric` / the monospace numeric stack so digits do not shift layout.

The helper chooses label positions; rendering them as DOM, canvas, or texture labels remains the consumer's choice.

## Confidence hatching

The contract attribute is uppercase `_CONFIDENCE`, one scalar per surface vertex in `[0,1]`; lower means less reliable. Missing vertices count as confidence `1` in display helpers. Since #257 land vertices carry `0.001` and evidence class 3: do not hatch land. Below `tokens.confidence.lowThreshold`, the fragment shader mixes a diagonal screen-space hatch toward the theme hatch color. Hatching is intentionally view-stable and does not imply a metric scale on the seabed.

`withMockConfidence(scene)` preserves an existing `_CONFIDENCE` array. Only absent confidence is filled by deterministic `mockConfidence01`, and `_CONFIDENCE_PROVENANCE` states which path was used. This mock exists only until `#171` supplies product confidence; never present mock hatching as measured uncertainty.

## Confidence map (green to red)

`confidenceColor01(confidence, evidence)` colours a face by confidence instead of depth (#257): the class sets the hue, the number the lightness inside it. Without a class the third of the number decides. Each evidence class has a third of the scale: red below `tokens.confidence.amberFrom` (1/3), amber below `greenFrom` (2/3), green from there.
The ramp jumps at both limits, so no colour looks like that of another class, and its luminance grows with confidence, so the map also reads without hue. Faces below `lowThreshold`, the assumed ones, are
hatched. Land is drawn in the land colour and is never on the scale.

- Colour a face by `_FACE_CONFIDENCE`, never by the mean of its corners: a corner can sit on a sounding while the face is a guess.
- `_EVIDENCE` / `_FACE_EVIDENCE` give the class: 0 assumed, 1 bounded, 2 measured, 3 land.
- `synthetic/assumed` holds the isobaths whose course is assumed; they are drawn dashed.
- The legend says what the colour means: green "charted data right here", amber "limited from both sides by charted data", red "assumed". No metres and no promise of accuracy: green and amber did not differ in
  error relative to the contour interval.

## S-52-like advisory mode

This mode is **S-52-like**, not certified ECDIS symbology. It borrows the day-display depth-shade logic for appraisal of the advisory reconstruction.

- `s52Settings({draftM, underKeelClearanceM})` defaults `safetyContourM` to draft plus under-keel clearance. Validation requires `shallow <= safety <= deep`.
- `s52Band` boundaries are exact: `<0` intertidal, `<=shallow` very shallow, `<=safety` shallow, `<=deep` medium-deep, otherwise deep.
- `s52UniformValues` converts the four shades to linear RGB and packs thresholds for the fragment shader. Because depth is interpolated per fragment, band boundaries are crisp rather than quantized to mesh vertices.
- `resolveSafetyContour(requested, available)` follows the ECDIS-like fallback rule: choose the next deeper available contour, or the deepest available contour when none is deep enough.
- `contourLineWidthPx` returns the bold width for the resolved safety contour. The current web preview draws that emphasis as a ribbon because WebGL line width is implementation-limited.

Depth shades remain advisory reconstruction colors. They are not authoritative depth areas and must not remove the “advisory reconstruction — NOT navigational depth” notice.

## Preview and gate captures

The preview harness compares the existing viewer with the tokenized viewer on the three manifest presets. It uses C++ `tension_viewer_recompute` only to export already-computed scene data; the JavaScript does not calculate pipeline geometry.

Commands:

```
cmake --build build/debug -- -j4
(cd web/tokens && npm test)
(cd web/tokens && npm run capture)
```

`npm run capture` writes gitignored PNGs under `gates/179_visual_system/`:

- `179_before_gr3cfqqk_rc22.png`, `179_after_gr3cfqqk_rc22.png`, `179_after_gr3cfqqk_rc22_s52.png`
- `179_before_gr4app12_rc22.png`, `179_after_gr4app12_rc22.png`, `179_after_gr4app12_rc22_s52.png`
- `179_before_us5ny1cm.png`, `179_after_us5ny1cm.png`, `179_after_us5ny1cm_s52.png`

Chromium must allow software WebGL in headless runs. The capture script already passes `--use-angle=swiftshader --enable-unsafe-swiftshader`; removing the latter can produce blank canvases on current Chromium builds. Override the browser with `CHROME=...`, the build tree with `BUILD_DIR=...`, or output directory with `OUT_DIR=...`.

## Diagnostics

- **Blank black/transparent after-image:** check the browser console for WebGL context creation failure; restore the SwiftShader flags or set `CHROME` to a browser with working WebGL.
- **S-52 image looks continuous:** check that the material uniforms include `s52UniformValues()` and `uUseS52=1`, and that geometry has the scalar `depth` attribute.
- **No hatching:** inspect `_CONFIDENCE` length and range; it must match the vertex count. If `_CONFIDENCE_PROVENANCE` mentions the mock, product confidence has not arrived.
- **Wrong emphasized contour:** print the requested draft/UKC safety contour, available contour levels, and result of `resolveSafetyContour`.
- **Labels missing:** check input segment length against `minLengthM`; very short generalized contour segments are intentionally skipped.
- **Color too dark or washed out:** verify sRGB-to-linear conversion is applied exactly once. Do not compensate by editing the ramp.
