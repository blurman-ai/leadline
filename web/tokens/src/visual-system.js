import { tokens } from './tokens.js';

const clamp = (value, lo, hi) => Math.min(hi, Math.max(lo, value));
export const clamp01 = (value) => clamp(Number.isFinite(value) ? value : 0, 0, 1);

export function sampleDepthRamp(t, stops = tokens.color.depthRampDeep) {
  const x = clamp01(t);
  for (let i = 1; i < stops.length; i += 1) {
    if (x <= stops[i][0]) {
      const a = stops[i - 1];
      const b = stops[i];
      const k = (x - a[0]) / (b[0] - a[0]);
      return [1, 2, 3].map((channel) => a[channel] + (b[channel] - a[channel]) * k);
    }
  }
  const last = stops[stops.length - 1];
  return [last[1], last[2], last[3]];
}

export function depthColor01(depth, minDepth, maxDepth) {
  const span = maxDepth - minDepth;
  return sampleDepthRamp(span > 0 ? (depth - minDepth) / span : 0.5);
}

export function srgbToLinear01(rgb) {
  return rgb.map((v) => (v <= 0.04045 ? v / 12.92 : ((v + 0.055) / 1.055) ** 2.4));
}

export function rgb01ToHex(rgb) {
  const part = (v) => Math.round(clamp01(v) * 255).toString(16).padStart(2, '0');
  return `#${part(rgb[0])}${part(rgb[1])}${part(rgb[2])}`;
}

export function hexToRgb01(hex) {
  const value = hex.startsWith('#') ? hex.slice(1) : hex;
  if (!/^[0-9a-fA-F]{6}$/.test(value)) throw new Error(`expected #rrggbb, got ${hex}`);
  return [0, 2, 4].map((i) => parseInt(value.slice(i, i + 2), 16) / 255);
}

export function s52Settings(overrides = {}) {
  const draft = overrides.draftM ?? tokens.s52.defaultDraftM;
  const ukc = overrides.underKeelClearanceM ?? tokens.s52.defaultUnderKeelClearanceM;
  const safety = overrides.safetyContourM ?? draft + ukc;
  const shallow = overrides.shallowContourM ?? tokens.s52.defaultShallowContourM;
  const deep = overrides.deepContourM ?? tokens.s52.defaultDeepContourM;
  for (const [name, value] of Object.entries({ draft, ukc, safety, shallow, deep })) {
    if (!Number.isFinite(value)) throw new Error(`${name} must be finite`);
  }
  if (!(shallow <= safety && safety <= deep)) throw new Error('expected shallow <= safety <= deep contour');
  return Object.freeze({ draftM: draft, underKeelClearanceM: ukc, safetyContourM: safety, shallowContourM: shallow, deepContourM: deep });
}

export function s52Band(depth, settings = s52Settings()) {
  if (!Number.isFinite(depth)) throw new Error('depth must be finite');
  if (depth < 0) return 'intertidal';
  if (depth <= settings.shallowContourM) return 'veryShallow';
  if (depth <= settings.safetyContourM) return 'shallow';
  if (depth <= settings.deepContourM) return 'mediumDeep';
  return 'deep';
}

export function s52Color01(depth, settings = s52Settings()) {
  return hexToRgb01(tokens.color.s52Day[s52Band(depth, settings)]);
}

export function resolveSafetyContour(requestedM, availableContoursM) {
  if (!Number.isFinite(requestedM)) throw new Error('requested safety contour must be finite');
  const levels = [...new Set(availableContoursM.filter(Number.isFinite))].sort((a, b) => a - b);
  if (!levels.length) throw new Error('at least one available contour is required');
  return levels.find((level) => level >= requestedM) ?? levels[levels.length - 1];
}

export function contourLineWidthPx(levelM, safetyContourM) {
  const safety = Math.abs(levelM - safetyContourM) < 1e-9;
  return safety ? tokens.s52.safetyContourWidthPx : tokens.s52.contourWidthPx;
}

export function confidenceAt(surface, vertexIndex) {
  const confidence = surface?._CONFIDENCE;
  if (!Array.isArray(confidence) && !ArrayBuffer.isView(confidence)) return 1;
  return clamp01(confidence[vertexIndex] ?? 1);
}

// `evidence`, the class 0, 1 or 2 of the engine, decides where it is given: only the assumed class is hatched.
export function confidenceHatchOpacity(confidence, evidence) {
  if (evidence === 1 || evidence === 2) return 0;
  const threshold = tokens.confidence.lowThreshold;
  const x = clamp01((threshold - clamp01(confidence)) / threshold);
  return tokens.confidence.hatchOpacity * x;
}

// Colour of the confidence map at a support from 0, far from charted depths, to 1, on one.
export function supportColor01(support) {
  return sampleDepthRamp(support, tokens.confidence.supportRamp);
}

// The same in GLSL, for a colour from the support at the pixel: between two vertices the ramp is not a straight line.
export function supportColorGlsl() {
  const stops = tokens.confidence.supportRamp;
  const f = (value) => value.toFixed(6);
  const rgb = (stop) => `vec3(${stop.slice(1).map(f).join(', ')})`;
  const steps = stops.slice(1).map(
    (stop, i) => `  c = mix(c, ${rgb(stop)}, clamp((support - ${f(stops[i][0])}) / ${f(stop[0] - stops[i][0])}, 0.0, 1.0));`,
  );
  return `vec3 leadlineSupportColor(float support) {\n  vec3 c = ${rgb(stops[0])};\n${steps.join('\n')}\n  return c;\n}\n`;
}

export function mockConfidence01(nx, ny) {
  const x = clamp01(nx) * 2 - 1;
  const y = clamp01(ny) * 2 - 1;
  const broadGap = Math.max(0, Math.sin(2.2 * x - 1.1 * y + 0.35)) ** 3;
  const patch = Math.max(0, Math.sin(5.1 * x + 2.7 * y) * Math.cos(3.3 * x - 4.4 * y)) ** 2;
  return clamp01(0.88 - 0.6 * broadGap - 0.18 * patch);
}

export function withMockConfidence(scene) {
  const [xmin, ymin, xmax, ymax] = scene.bbox;
  const sx = Math.max(1e-9, xmax - xmin);
  const sy = Math.max(1e-9, ymax - ymin);
  return {
    ...scene,
    surfaces: (scene.surfaces || []).map((surface) => ({
      ...surface,
      _CONFIDENCE: surface._CONFIDENCE ?? surface.vertices.map(([x, y]) => mockConfidence01((x - xmin) / sx, (y - ymin) / sy)),
      _CONFIDENCE_PROVENANCE: surface._CONFIDENCE ? 'product _CONFIDENCE attribute' : 'mock display attribute — replace with product confidence from #171',
    })),
  };
}

export function contourLabelPlacements(segments, options = {}) {
  const maxLabels = options.maxLabels ?? 36;
  const minLengthM = options.minLengthM ?? 0;
  const minSeparationM = options.minSeparationM ?? 0;
  const byLevel = new Map();
  for (const seg of segments) {
    const dx = seg.b[0] - seg.a[0];
    const dy = seg.b[1] - seg.a[1];
    const length = Math.hypot(dx, dy);
    if (length < minLengthM) continue;
    const level = seg.level ?? seg.a[2];
    if (!byLevel.has(level)) byLevel.set(level, []);
    byLevel.get(level).push({ ...seg, level, length });
  }
  const levelRows = [...byLevel.entries()].sort((a, b) => a[0] - b[0]);
  const perLevel = Math.max(1, Math.floor(maxLabels / Math.max(1, levelRows.length)));
  const out = [];
  for (const [level, rows] of levelRows) {
    rows.sort((a, b) => (a.a[0] + a.b[0]) - (b.a[0] + b.b[0]) || (a.a[1] + a.b[1]) - (b.a[1] + b.b[1]));
    const stride = Math.max(1, Math.ceil(rows.length / perLevel));
    const chosen = [];
    for (let i = Math.floor(stride / 2); i < rows.length && out.length < maxLabels; i += stride) {
      const seg = rows[i];
      const mx = (seg.a[0] + seg.b[0]) / 2;
      const my = (seg.a[1] + seg.b[1]) / 2;
      if (chosen.some((other) => Math.hypot(mx - other[0], my - other[1]) < minSeparationM)) continue;
      chosen.push([mx, my]);
      out.push({
        level,
        text: String(level).replace(/\.0+$/, ''),
        x: (seg.a[0] + seg.b[0]) / 2,
        y: (seg.a[1] + seg.b[1]) / 2,
        depth: (seg.a[2] + seg.b[2]) / 2,
        angleRad: Math.atan2(seg.b[1] - seg.a[1], seg.b[0] - seg.a[0]),
        lengthM: seg.length,
      });
    }
  }
  return out.sort((a, b) => a.level - b.level || a.x - b.x || a.y - b.y);
}

export function reliefLightVectors() {
  const altitude = (tokens.relief.altitudeDeg * Math.PI) / 180;
  return tokens.relief.azimuthsDeg.map((azimuthDeg) => {
    const azimuth = (azimuthDeg * Math.PI) / 180;
    return [
      Math.cos(altitude) * Math.cos(azimuth),
      Math.sin(altitude),
      Math.cos(altitude) * Math.sin(azimuth),
    ];
  });
}

export const reliefShaderChunk = `
uniform vec3 uReliefLights[6];
uniform float uReliefWeights[6];
uniform float uReliefAmbient;
uniform float uReliefStrength;
uniform vec3 uHatchColor;
uniform float uHatchSpacingPx;
uniform float uHatchOpacity;
uniform float uLowConfidence;
uniform float uUseS52;
uniform vec3 uS52Thresholds;
uniform vec3 uS52Intertidal;
uniform vec3 uS52VeryShallow;
uniform vec3 uS52Shallow;
uniform vec3 uS52MediumDeep;
uniform vec3 uS52Deep;

float leadlineMultidirectionalRelief(vec3 rawNormal) {
  vec3 n = normalize(rawNormal);
  if (n.y < 0.0) n = -n;
  float illumination = 0.0;
  for (int i = 0; i < 6; i++) {
    illumination += uReliefWeights[i] * max(dot(n, normalize(uReliefLights[i])), 0.0);
  }
  return clamp(uReliefAmbient + uReliefStrength * illumination, 0.0, 1.25);
}

vec3 leadlineS52Color(float depth) {
  if (depth < 0.0) return uS52Intertidal;
  if (depth <= uS52Thresholds.x) return uS52VeryShallow;
  if (depth <= uS52Thresholds.y) return uS52Shallow;
  if (depth <= uS52Thresholds.z) return uS52MediumDeep;
  return uS52Deep;
}

vec3 leadlineApplyConfidenceHatch(vec3 color, float confidence) {
  float phase = fract((gl_FragCoord.x + gl_FragCoord.y) / uHatchSpacingPx);
  float distanceToLine = min(phase, 1.0 - phase) * uHatchSpacingPx;
  float stripe = 1.0 - smoothstep(0.45, 0.95, distanceToLine);
  float uncertainty = confidence < uLowConfidence ? 1.0 : 0.0; // the class ends here, no soft edge into the next
  return mix(color, uHatchColor, stripe * uncertainty * uHatchOpacity);
}
`;

export const surfaceVertexShader = `
varying vec3 vColor;
varying vec3 vNormal;
varying float vConfidence;
varying float vDepth;
attribute float confidence;
attribute float depth;

void main() {
  vColor = color;
  vNormal = normal;
  vConfidence = confidence;
  vDepth = depth;
  gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
}
`;

export const surfaceFragmentShader = `
varying vec3 vColor;
varying vec3 vNormal;
varying float vConfidence;
varying float vDepth;
${reliefShaderChunk}

void main() {
  vec3 baseColor = mix(vColor, leadlineS52Color(vDepth), step(0.5, uUseS52));
  vec3 color = baseColor * leadlineMultidirectionalRelief(vNormal);
  color = leadlineApplyConfidenceHatch(color, vConfidence);
  gl_FragColor = vec4(color, 1.0);
  #include <colorspace_fragment>
}
`;

export function s52UniformValues(settings = s52Settings()) {
  const linearHex = (hex) => srgbToLinear01(hexToRgb01(hex));
  return {
    uUseS52: { value: 0 },
    uS52Thresholds: { value: [settings.shallowContourM, settings.safetyContourM, settings.deepContourM] },
    uS52Intertidal: { value: linearHex(tokens.color.s52Day.intertidal) },
    uS52VeryShallow: { value: linearHex(tokens.color.s52Day.veryShallow) },
    uS52Shallow: { value: linearHex(tokens.color.s52Day.shallow) },
    uS52MediumDeep: { value: linearHex(tokens.color.s52Day.mediumDeep) },
    uS52Deep: { value: linearHex(tokens.color.s52Day.deep) },
  };
}

export function reliefUniformValues(theme = tokens.color.light) {
  return {
    uReliefLights: { value: reliefLightVectors() },
    uReliefWeights: { value: [...tokens.relief.weights] },
    uReliefAmbient: { value: tokens.relief.ambient },
    uReliefStrength: { value: tokens.relief.strength },
    uHatchColor: { value: srgbToLinear01(hexToRgb01(theme.hatch)) },
    uHatchSpacingPx: { value: tokens.confidence.hatchSpacingPx },
    uHatchOpacity: { value: tokens.confidence.hatchOpacity },
    uLowConfidence: { value: tokens.confidence.lowThreshold },
  };
}
