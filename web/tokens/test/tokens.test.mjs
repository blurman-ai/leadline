import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';
import {
  confidenceAt,
  confidenceHatchOpacity,
  contourLabelPlacements,
  contourLineWidthPx,
  depthColor01,
  hexToRgb01,
  mockConfidence01,
  reliefLightVectors,
  reliefShaderChunk,
  resolveSafetyContour,
  rgb01ToHex,
  s52Band,
  s52Color01,
  s52Settings,
  s52UniformValues,
  sampleDepthRamp,
  srgbToLinear01,
  surfaceFragmentShader,
  tokens,
  supportColor01,
  supportColorGlsl,
  withMockConfidence,
} from '../src/index.js';
import { renderTokensCss } from '../scripts/build-css.mjs';

test('cmocean deep endpoints and interpolation are deterministic', () => {
  assert.equal(rgb01ToHex(sampleDepthRamp(0)), '#fdfecc');
  assert.equal(rgb01ToHex(sampleDepthRamp(1)), '#281a2c');
  assert.equal(rgb01ToHex(sampleDepthRamp(-1)), '#fdfecc');
  const mid = sampleDepthRamp((tokens.color.depthRampDeep[0][0] + tokens.color.depthRampDeep[1][0]) / 2);
  assert.ok(mid[0] < tokens.color.depthRampDeep[0][1] && mid[0] > tokens.color.depthRampDeep[1][1]);
  assert.equal(rgb01ToHex(depthColor01(0, 0, 10)), '#fdfecc');
  assert.equal(rgb01ToHex(depthColor01(10, 0, 10)), '#281a2c');
});

test('S-52-like bands use draft-derived safety contour and exact boundaries', () => {
  const settings = s52Settings({ draftM: 7.8, underKeelClearanceM: 2.2, shallowContourM: 5, deepContourM: 30 });
  assert.equal(settings.safetyContourM, 10);
  assert.equal(s52Band(-0.1, settings), 'intertidal');
  assert.equal(s52Band(5, settings), 'veryShallow');
  assert.equal(s52Band(5.1, settings), 'shallow');
  assert.equal(s52Band(10, settings), 'shallow');
  assert.equal(s52Band(10.1, settings), 'mediumDeep');
  assert.equal(s52Band(30, settings), 'mediumDeep');
  assert.equal(s52Band(30.1, settings), 'deep');
  assert.deepEqual(s52Color01(3, settings), hexToRgb01(tokens.color.s52Day.veryShallow));
  const uniforms = s52UniformValues(settings);
  assert.deepEqual(uniforms.uS52Thresholds.value, [5, 10, 30]);
  assert.deepEqual(uniforms.uS52VeryShallow.value, srgbToLinear01(hexToRgb01(tokens.color.s52Day.veryShallow)));
  assert.match(surfaceFragmentShader, /leadlineS52Color\(vDepth\)/);
  assert.equal(contourLineWidthPx(10, 10), tokens.s52.safetyContourWidthPx);
  assert.equal(contourLineWidthPx(5, 10), tokens.s52.contourWidthPx);
});

test('requested safety contour resolves to the next deeper available contour', () => {
  assert.equal(resolveSafetyContour(10, [2, 5, 10, 20, 30]), 10);
  assert.equal(resolveSafetyContour(11, [2, 5, 10, 20, 30]), 20);
  assert.equal(resolveSafetyContour(31, [2, 5, 10, 20, 30]), 30);
  assert.throws(() => resolveSafetyContour(10, []), /at least one/);
});

test('mock confidence is deterministic, bounded, and visibly exercises hatching', () => {
  assert.equal(mockConfidence01(0.31, 0.77), mockConfidence01(0.31, 0.77));
  let low = 0;
  for (let i = 0; i < 100; i += 1) {
    const c = mockConfidence01((i * 37 % 100) / 100, (i * 53 % 100) / 100);
    assert.ok(c >= 0 && c <= 1);
    if (c < tokens.confidence.lowThreshold) low += 1;
  }
  assert.ok(low > 0, 'mock should contain low-confidence hatching samples');
  assert.equal(confidenceHatchOpacity(1), 0);
  assert.ok(confidenceHatchOpacity(0) > 0);
});

test('withMockConfidence writes the contracted uppercase per-vertex attribute', () => {
  const scene = { bbox: [0, 0, 10, 20, 0, 5], surfaces: [{ vertices: [[0, 0], [10, 20]], z: [1, 2] }] };
  const out = withMockConfidence(scene);
  assert.equal(out.surfaces[0]._CONFIDENCE.length, 2);
  assert.match(out.surfaces[0]._CONFIDENCE_PROVENANCE, /mock display attribute/);
  assert.equal(confidenceAt(out.surfaces[0], 0), out.surfaces[0]._CONFIDENCE[0]);
  assert.equal(confidenceAt({}, 0), 1);
  const product = withMockConfidence({ ...scene, surfaces: [{ ...scene.surfaces[0], _CONFIDENCE: [0.2, 0.8] }] });
  assert.deepEqual([...product.surfaces[0]._CONFIDENCE], [0.2, 0.8]);
  assert.match(product.surfaces[0]._CONFIDENCE_PROVENANCE, /product/);
});

test('contour label placements are deterministic and tangent to their segment', () => {
  const segments = Array.from({ length: 12 }, (_, i) => ({
    level: 10,
    a: [i * 10, i % 3, 10],
    b: [i * 10 + 8, i % 3 + 2, 10],
  }));
  const labels = contourLabelPlacements(segments, { maxLabels: 4, minLengthM: 2 });
  assert.deepEqual(labels, contourLabelPlacements(segments, { maxLabels: 4, minLengthM: 2 }));
  assert.ok(labels.length > 0 && labels.length <= 4);
  assert.ok(labels.every((label) => label.text === '10'));
  assert.ok(labels.every((label) => Number.isFinite(label.angleRad)));
  const separated = contourLabelPlacements(segments, { maxLabels: 12, minLengthM: 2, minSeparationM: 25 });
  for (let i = 0; i < separated.length; i += 1) {
    for (let j = i + 1; j < separated.length; j += 1) {
      assert.ok(Math.hypot(separated[i].x - separated[j].x, separated[i].y - separated[j].y) >= 25);
    }
  }
});

test('relief shader is multidirectional and confidence-aware', () => {
  assert.equal(reliefLightVectors().length, 6);
  const weightSum = tokens.relief.weights.reduce((a, b) => a + b, 0);
  assert.ok(Math.abs(weightSum - 1) < 1e-9);
  assert.match(reliefShaderChunk, /for \(int i = 0; i < 6; i\+\+\)/);
  assert.match(reliefShaderChunk, /gl_FragCoord/);
  assert.match(surfaceFragmentShader, /leadlineApplyConfidenceHatch/);
});

test('generated CSS contract on disk matches tokens.js', () => {
  assert.equal(readFileSync(new URL('../styles/tokens.css', import.meta.url), 'utf8'), renderTokensCss());
});

test('confidence map is one scale without a step and reads by lightness alone', () => {
  const luminance = (rgb) => {
    const [r, g, b] = srgbToLinear01(rgb);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b;
  };
  let before = supportColor01(0);
  for (let i = 1; i <= 300; i += 1) {
    const now = supportColor01(i / 300);
    assert.ok(luminance(now) > luminance(before), `lightness falls at ${i / 300}`);
    now.forEach((value, k) => assert.ok(Math.abs(value - before[k]) < 0.01, `step at ${i / 300}`));
    before = now;
  }
});

test('the shader has the same colours as the legend', () => {
  const vec3 = /vec3\(([^)]*)\)/g;
  const glsl = supportColorGlsl();
  const colours = [...glsl.matchAll(vec3)].map((m) => m[1].split(',').map(Number));
  const from = [...glsl.matchAll(/support - ([\d.]+)\) \/ ([\d.]+)/g)].map((m) => [Number(m[1]), Number(m[2])]);
  const mix = (s) => from.reduce((c, [at, width], i) => {
    const k = Math.min(1, Math.max(0, (s - at) / width));
    return c.map((value, channel) => value + (colours[i + 1][channel] - value) * k);
  }, colours[0]);
  for (let i = 0; i <= 100; i += 1) {
    const want = supportColor01(i / 100);
    mix(i / 100).forEach((value, k) => assert.ok(Math.abs(value - want[k]) < 1e-4, `at ${i / 100}`));
  }
});

test('only the assumed class is hatched, whatever the number', () => {
  for (const c of [0, 0.2, 1 / 3, 0.9]) for (const evidence of [1, 2]) assert.equal(confidenceHatchOpacity(c, evidence), 0);
  assert.ok(confidenceHatchOpacity(0.1, 0) > 0);
  assert.doesNotMatch(surfaceFragmentShader, /smoothstep\(uLowConfidence/);
});
