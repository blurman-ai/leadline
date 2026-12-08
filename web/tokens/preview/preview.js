import * as THREE from 'three';
import { OrbitControls } from '../../../tools/viewer/vendor/OrbitControls.js';
import {
  contourLabelPlacements,
  depthColor01,
  reliefUniformValues,
  resolveSafetyContour,
  rgb01ToHex,
  s52Color01,
  s52Settings,
  s52UniformValues,
  sampleDepthRamp,
  srgbToLinear01,
  surfaceFragmentShader,
  surfaceVertexShader,
  tokens,
  withMockConfidence,
} from '../src/index.js';

const params = new URLSearchParams(location.search);
const scenePath = params.get('scene') || './generated/gr3cfqqk_rc22.json';
const mode = params.get('mode') || 'perceptual';
const projector = params.get('theme') === 'projector';
if (projector) document.body.dataset.llTheme = 'projector';
const theme = projector ? tokens.color.projector : tokens.color.light;

const canvas = document.getElementById('c');
const labelRoot = document.getElementById('labels');
const errorBox = document.getElementById('error');
const renderer = new THREE.WebGLRenderer({ canvas, antialias: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.setSize(innerWidth, innerHeight);
const scene3 = new THREE.Scene();
scene3.background = new THREE.Color(theme.paper);
const camera = new THREE.PerspectiveCamera(42, innerWidth / innerHeight, 0.1, 1e7);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.zoomToCursor = true;

let cx = 0;
let cy = 0;
let refD = 0;
let vexag = 1;
let span = 1;
let surfaceMesh = null;
const soundingLabels = [];
const contourLabels = [];

function pos(x, y, depth) {
  return new THREE.Vector3(x - cx, (refD - depth) * vexag, -(y - cy));
}

function linear(rgb) {
  return srgbToLinear01(rgb);
}

function depthRgb(depth, zmin, zmax, settings) {
  return mode === 's52' ? s52Color01(depth, settings) : depthColor01(depth, zmin, zmax);
}

function shaderUniforms(settings) {
  const source = reliefUniformValues(theme);
  const s52 = s52UniformValues(settings);
  return {
    uReliefLights: { value: source.uReliefLights.value.map((v) => new THREE.Vector3(...v)) },
    uReliefWeights: { value: source.uReliefWeights.value },
    uReliefAmbient: { value: source.uReliefAmbient.value },
    uReliefStrength: { value: source.uReliefStrength.value },
    uHatchColor: { value: new THREE.Color(...source.uHatchColor.value) },
    uHatchSpacingPx: { value: source.uHatchSpacingPx.value },
    uHatchOpacity: { value: source.uHatchOpacity.value },
    uLowConfidence: { value: source.uLowConfidence.value },
    uUseS52: { value: mode === 's52' ? 1 : 0 },
    uS52Thresholds: { value: new THREE.Vector3(...s52.uS52Thresholds.value) },
    uS52Intertidal: { value: new THREE.Color(...s52.uS52Intertidal.value) },
    uS52VeryShallow: { value: new THREE.Color(...s52.uS52VeryShallow.value) },
    uS52Shallow: { value: new THREE.Color(...s52.uS52Shallow.value) },
    uS52MediumDeep: { value: new THREE.Color(...s52.uS52MediumDeep.value) },
    uS52Deep: { value: new THREE.Color(...s52.uS52Deep.value) },
  };
}

function buildSurface(surface, settings) {
  const zmin = Math.min(...surface.z);
  const zmax = Math.max(...surface.z);
  const positions = new Float32Array(surface.vertices.length * 3);
  const colors = new Float32Array(surface.vertices.length * 3);
  const confidence = new Float32Array(surface.vertices.length);
  const depths = new Float32Array(surface.vertices.length);
  for (let i = 0; i < surface.vertices.length; i += 1) {
    const [x, y] = surface.vertices[i];
    const depth = surface.z[i];
    const p = pos(x, y, depth);
    positions.set([p.x, p.y, p.z], i * 3);
    colors.set(linear(depthRgb(depth, zmin, zmax, settings)), i * 3);
    confidence[i] = surface._CONFIDENCE?.[i] ?? 1;
    depths[i] = depth;
  }
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.BufferAttribute(positions, 3));
  geometry.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  geometry.setAttribute('confidence', new THREE.BufferAttribute(confidence, 1));
  geometry.setAttribute('depth', new THREE.BufferAttribute(depths, 1));
  geometry.setIndex(surface.triangles.flat());
  geometry.computeVertexNormals();
  const material = new THREE.ShaderMaterial({
    vertexShader: surfaceVertexShader,
    fragmentShader: surfaceFragmentShader,
    uniforms: shaderUniforms(settings),
    vertexColors: true,
    side: THREE.DoubleSide,
  });
  surfaceMesh = new THREE.Mesh(geometry, material);
  scene3.add(surfaceMesh);

  if (params.get('wire') === '1') {
    const wire = new THREE.LineSegments(
      new THREE.WireframeGeometry(geometry),
      new THREE.LineBasicMaterial({ color: theme.hairline, transparent: true, opacity: 0.22 }),
    );
    scene3.add(wire);
  }
}

function layerStyle(name) {
  const styles = {
    'map/contours': { color: theme.contour, opacity: 0.46, lift: 0.00025 },
    'map/walls': { color: theme.coastline, opacity: 0.92, lift: 0.00045 },
    'truth/holdout': { color: theme.truth, opacity: 0.96, lift: 0.0007 },
    'naive/isobath': { color: theme.naive, opacity: 0.8, lift: 0.0008 },
    'synthetic/live': { color: theme.synthetic, opacity: 0.96, lift: 0.0009 },
    'map/soundings': { color: theme.sounding, opacity: 0.9, lift: 0.00055 },
  };
  return styles[name] || { color: theme.muted, opacity: 0.55, lift: 0.0004 };
}

function primitivePoints(layer, prim) {
  return prim.pts.map(([x, y, depth]) => {
    const p = pos(x, y, depth);
    p.y += span * layerStyle(layer.name).lift;
    return p;
  });
}

function addLineLayer(layer) {
  const style = layerStyle(layer.name);
  for (const prim of layer.prims) {
    const points = primitivePoints(layer, prim);
    const geometry = new THREE.BufferGeometry().setFromPoints(points);
    const material = new THREE.LineBasicMaterial({ color: style.color, transparent: true, opacity: style.opacity });
    const object = layer.kind === 'polyline' ? new THREE.Line(geometry, material) : new THREE.LineSegments(geometry, material);
    scene3.add(object);
  }
}

function selectSoundingsForDisplay(points, cellSizeM, maxCount) {
  const cells = new Map();
  points.forEach(([x, y, depth], index) => {
    const key = `${Math.floor(x / cellSizeM)}:${Math.floor(y / cellSizeM)}`;
    const current = cells.get(key);
    if (!current || depth < current[1][2]) cells.set(key, [index, [x, y, depth]]);
  });
  const rows = [...cells.values()].sort((a, b) => a[0] - b[0]);
  if (rows.length <= maxCount) return rows.map(([index, point]) => [index, point]);
  const stride = rows.length / maxCount;
  return Array.from({ length: maxCount }, (_, i) => rows[Math.floor(i * stride)])
    .map(([index, point]) => [index, point]);
}

function addSoundings(layer) {
  const prim = layer.prims[0];
  if (!prim) return;
  const points = primitivePoints(layer, prim);
  const geometry = new THREE.BufferGeometry().setFromPoints(points);
  const material = new THREE.PointsMaterial({ color: theme.sounding, size: 3.2, sizeAttenuation: false, transparent: true, opacity: 0.82 });
  scene3.add(new THREE.Points(geometry, material));

  for (const [index, [x, y, depth]] of selectSoundingsForDisplay(prim.pts, span * 0.03, 90)) {
    const el = document.createElement('div');
    el.className = 'label ll-sounding-label';
    el.textContent = depth < 10 ? depth.toFixed(1) : String(Math.round(depth));
    labelRoot.appendChild(el);
    soundingLabels.push({ el, at: pos(x, y, depth), index });
  }
}

function chainSegments(segments) {
  const unused = segments.map((seg) => seg);
  const chains = [];
  const near = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]) < 1e-6;
  while (unused.length) {
    const first = unused.shift();
    const chain = [first.a, first.b];
    let extended = true;
    while (extended) {
      extended = false;
      for (let i = 0; i < unused.length; i += 1) {
        const seg = unused[i];
        if (near(chain[chain.length - 1], seg.a)) chain.push(seg.b);
        else if (near(chain[chain.length - 1], seg.b)) chain.push(seg.a);
        else if (near(chain[0], seg.b)) chain.unshift(seg.a);
        else if (near(chain[0], seg.a)) chain.unshift(seg.b);
        else continue;
        unused.splice(i, 1);
        extended = true;
        break;
      }
    }
    chains.push(chain);
  }
  return chains;
}

function appendRibbonChain(positions, chain, widthM) {
  if (chain.length < 2) return;
  const left = [];
  const right = [];
  for (let i = 0; i < chain.length; i += 1) {
    const prev = chain[Math.max(0, i - 1)];
    const next = chain[Math.min(chain.length - 1, i + 1)];
    const dx = next[0] - prev[0];
    const dy = next[1] - prev[1];
    const len = Math.hypot(dx, dy) || 1;
    const ox = (-dy / len) * widthM * 0.5;
    const oy = (dx / len) * widthM * 0.5;
    const depth = chain[i][2];
    left.push(pos(chain[i][0] - ox, chain[i][1] - oy, depth));
    right.push(pos(chain[i][0] + ox, chain[i][1] + oy, depth));
  }
  for (let i = 0; i + 1 < chain.length; i += 1) {
    positions.push(left[i], right[i], left[i + 1], right[i], right[i + 1], left[i + 1]);
  }
}

function addSafetyContourRibbons(layer, safetyLevel) {
  const segments = [];
  for (const prim of layer.prims || []) {
    for (let i = 0; i + 1 < prim.pts.length; i += 2) {
      if (Math.abs(prim.pts[i][2] - safetyLevel) < 1e-9) segments.push({ a: prim.pts[i], b: prim.pts[i + 1] });
    }
  }
  const positions = [];
  for (const chain of chainSegments(segments)) appendRibbonChain(positions, chain, span * 0.003);
  if (!positions.length) return;
  for (const p of positions) p.y += span * 0.001;
  const geometry = new THREE.BufferGeometry().setFromPoints(positions);
  const material = new THREE.MeshBasicMaterial({ color: theme.safetyContour, transparent: true, opacity: 0.86, side: THREE.DoubleSide });
  scene3.add(new THREE.Mesh(geometry, material));
}

function availableContourLevels(layer) {
  const levels = [];
  for (const prim of layer.prims || []) {
    for (const point of prim.pts) levels.push(point[2]);
  }
  return levels;
}

function lineSegmentsFromLayer(layer) {
  const segments = [];
  for (const prim of layer.prims || []) {
    for (let i = 0; i + 1 < prim.pts.length; i += 2) {
      segments.push({ a: prim.pts[i], b: prim.pts[i + 1], level: prim.pts[i][2] });
    }
  }
  return segments;
}

function addContourLabels(scene) {
  const source = scene.layers.find((layer) => layer.name === 'synthetic/live') ||
    scene.layers.find((layer) => layer.name === 'map/contours');
  if (!source) return;
  const placements = contourLabelPlacements(lineSegmentsFromLayer(source), {
    maxLabels: 24,
    minLengthM: span * 0.006,
    minSeparationM: span * 0.13,
  });
  for (const placement of placements) {
    const el = document.createElement('div');
    el.className = 'label ll-contour-label';
    el.textContent = placement.text;
    labelRoot.appendChild(el);
    contourLabels.push({
      el,
      a: pos(placement.x - Math.cos(placement.angleRad) * placement.lengthM / 2,
        placement.y - Math.sin(placement.angleRad) * placement.lengthM / 2, placement.depth),
      b: pos(placement.x + Math.cos(placement.angleRad) * placement.lengthM / 2,
        placement.y + Math.sin(placement.angleRad) * placement.lengthM / 2, placement.depth),
      at: pos(placement.x, placement.y, placement.depth),
    });
  }
}

function screenPosition(world) {
  const projected = world.clone().project(camera);
  return {
    visible: projected.z > -1 && projected.z < 1,
    x: (projected.x * 0.5 + 0.5) * innerWidth,
    y: (-projected.y * 0.5 + 0.5) * innerHeight,
  };
}

function placeDiv(el, x, y, angleDeg = 0) {
  el.style.transform = `translate(${x.toFixed(1)}px, ${y.toFixed(1)}px) rotate(${angleDeg.toFixed(1)}deg) translate(3px, -50%)`;
}

function updateLabels() {
  for (const item of soundingLabels) {
    const p = screenPosition(item.at);
    item.el.style.display = p.visible ? '' : 'none';
    if (p.visible) placeDiv(item.el, p.x, p.y);
  }
  for (const item of contourLabels) {
    const p = screenPosition(item.at);
    const a = screenPosition(item.a);
    const b = screenPosition(item.b);
    const visible = p.visible && a.visible && b.visible;
    item.el.style.display = visible ? '' : 'none';
    if (visible) {
      const angle = Math.atan2(b.y - a.y, b.x - a.x) * 180 / Math.PI;
      const normalized = angle > 90 || angle < -90 ? angle + 180 : angle;
      placeDiv(item.el, p.x, p.y, normalized);
    }
  }
}

function fillMetrics(payload) {
  const metrics = payload.metrics || {};
  const rows = [
    ['preset', payload.preset || '—'],
    ['nodes', metrics.originalNodes != null ? `${metrics.originalNodes}+${metrics.freeNodes}` : '—'],
    ['p95', metrics.p95_m != null ? `${metrics.p95_m.toFixed(1)} m` : '—'],
    ['recompute', metrics.wall_ms != null ? `${metrics.wall_ms.toFixed(0)} ms` : '—'],
  ];
  document.getElementById('metrics').innerHTML = rows.map(([k, v]) => `<span class="ll-muted">${k}</span><span>${v}</span>`).join('');
  document.getElementById('scene-name').textContent = payload.label || scenePath;
}

function fillLegend() {
  const rampBackground = mode === 's52'
    ? `linear-gradient(90deg, ${tokens.color.s52Day.veryShallow} 0 25%, ${tokens.color.s52Day.shallow} 25% 50%, ${tokens.color.s52Day.mediumDeep} 50% 75%, ${tokens.color.s52Day.deep} 75% 100%)`
    : `linear-gradient(90deg, ${Array.from({ length: 9 }, (_, i) => rgb01ToHex(sampleDepthRamp(i / 8))).join(',')})`;
  document.getElementById('ramp').style.background = rampBackground;
  const rows = [
    ['synthetic isobath', theme.synthetic],
    ['held-out truth', theme.truth],
    ['naive isobath', theme.naive],
    ['source contours', theme.contour],
  ];
  document.getElementById('legend').innerHTML = rows.map(([label, color]) =>
    `<div class="legend-row" style="color:${color}"><span class="legend-line"></span><span style="color:var(--ll-ink-soft)">${label}</span></div>`).join('') +
    '<div class="legend-row"><span class="hatch-sample"></span><span class="ll-muted">low confidence (mock)</span></div>';
  const modes = document.getElementById('modes');
  for (const [id, label] of [['perceptual', 'cmocean deep'], ['s52', 'S-52-like 4 shades']]) {
    const a = document.createElement('a');
    a.className = `mode${mode === id ? ' active' : ''}`;
    a.textContent = label;
    const next = new URL(location.href);
    next.searchParams.set('mode', id);
    a.href = next.toString();
    modes.appendChild(a);
  }
}

function configureCamera() {
  const target = new THREE.Vector3(0, 0, 0);
  camera.position.set(span * 0.58, span * 0.66, span * 0.58);
  camera.lookAt(target);
  controls.target.copy(target);
  controls.update();
  camera.far = span * 30;
  camera.updateProjectionMatrix();
}

function loadScene(scene) {
  const [xmin, ymin, xmax, ymax, zmin, zmax] = scene.bbox;
  cx = (xmin + xmax) / 2;
  cy = (ymin + ymax) / 2;
  refD = (zmin + zmax) / 2;
  span = Math.max(xmax - xmin, ymax - ymin) || 1;
  const zSpan = Math.max(1e-6, zmax - zmin);
  vexag = Number(params.get('vexag')) || Math.max(2, Math.min(18, (span * 0.17) / zSpan));
  configureCamera();
  const settings = s52Settings();
  const primary = scene.surfaces.find((surface) => surface.name === 'tension/live') || scene.surfaces[0];
  if (primary) buildSurface(primary, settings);
  for (const layer of scene.layers || []) {
    if (layer.name === 'map/soundings') addSoundings(layer);
    else if (layer.kind === 'line' || layer.kind === 'polyline') addLineLayer(layer);
  }
  if (mode === 's52') {
    const contours = scene.layers.find((layer) => layer.name === 'map/contours');
    if (contours) {
      const safetyLevel = resolveSafetyContour(settings.safetyContourM, availableContourLevels(contours));
      addSafetyContourRibbons(contours, safetyLevel);
    }
  }
  addContourLabels(scene);
}

async function main() {
  try {
    const response = await fetch(scenePath);
    if (!response.ok) throw new Error(`${scenePath}: HTTP ${response.status}`);
    const payload = await response.json();
    fillMetrics(payload);
    fillLegend();
    loadScene(withMockConfidence(payload.scene || payload));
    renderer.setAnimationLoop(() => {
      controls.update();
      renderer.render(scene3, camera);
      updateLabels();
    });
    window.__LL_PREVIEW_READY = true;
  } catch (error) {
    errorBox.style.display = 'block';
    errorBox.textContent = String(error && error.message ? error.message : error);
    throw error;
  }
}

addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});

main();
