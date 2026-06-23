// leadline interactive viewer — plotting only. Reads window.LEADLINE_VIEWER_DATA and draws.
// No geometry/depth/section math decides an output beyond display; the section reuses the
// face-marching contract of src/contour_tin.cpp (2 straddling edges per triangle -> 1 segment).
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

let D = window.LEADLINE_VIEWER_DATA;
if (!D) { throw new Error('viewer_data.js missing'); }

// --- scene setup ----------------------------------------------------------
const [xmin, xmax, ymin, ymax, zmin, zmax] = D.bbox;
const cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2, refD = (zmin + zmax) / 2;
const span = Math.max(xmax - xmin, ymax - ymin);
let vexag = 8;

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x11151c);
const camera = new THREE.PerspectiveCamera(50, innerWidth / innerHeight, 0.1, span * 50);
camera.position.set(span * 0.7, span * 0.6, span * 0.7);
const renderer = new THREE.WebGLRenderer({ canvas: document.getElementById('c'), antialias: true });
renderer.setPixelRatio(devicePixelRatio);
renderer.setSize(innerWidth, innerHeight);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
scene.add(new THREE.AmbientLight(0xffffff, 0.65));
const sun = new THREE.DirectionalLight(0xffffff, 0.8);
sun.position.set(1, 2, 1.5);
scene.add(sun);

// world (x,y,depth) -> scene (Y up; shallower = higher).
function pos(x, y, depth) { return new THREE.Vector3(x - cx, (refD - depth) * vexag, -(y - cy)); }
function depthColor(depth) {
  const t = zmax > zmin ? (depth - zmin) / (zmax - zmin) : 0.5;
  return new THREE.Color().setHSL(0.58 - 0.45 * (1 - t), 0.55, 0.35 + 0.25 * (1 - t)); // shallow warm, deep blue
}

// --- registry of toggleable layers ---------------------------------------
const layers = {};
function addLayer(id, obj) { layers[id] = obj; scene.add(obj); }

// --- surface (the toggled naive/geomorph mesh) ---------------------------
let surfMode = 'naive', tintConf = false;
// Активный z-слой поверхности: наив (база, неприкосновенен) / геоморф / тальвег (свой слой over наив).
function activeZ() {
  const s = D.surface;
  return surfMode === 'geomorph' ? s.z_geomorph : surfMode === 'thalweg' ? s.z_thalweg : s.z_naive;
}
const surfGeom = new THREE.BufferGeometry();
surfGeom.setIndex(D.surface.triangles.flat());
const surfMat = new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, flatShading: false,
  roughness: 0.9, metalness: 0.0 });
const surfMesh = new THREE.Mesh(surfGeom, surfMat);
addLayer('surface', surfMesh);

function rebuildSurface() {
  const V = D.surface.vertices, C = D.surface.confidence;
  const z = activeZ();
  const p = new Float32Array(V.length * 3), col = new Float32Array(V.length * 3);
  for (let i = 0; i < V.length; i++) {
    const v = pos(V[i][0], V[i][1], z[i]);
    p[i * 3] = v.x; p[i * 3 + 1] = v.y; p[i * 3 + 2] = v.z;
    const c = depthColor(z[i]);
    const k = tintConf ? Math.max(0.12, C[i]) : 1.0; // low confidence -> dimmer
    col[i * 3] = c.r * k; col[i * 3 + 1] = c.g * k; col[i * 3 + 2] = c.b * k;
  }
  surfGeom.setAttribute('position', new THREE.BufferAttribute(p, 3));
  surfGeom.setAttribute('color', new THREE.BufferAttribute(col, 3));
  surfGeom.computeVertexNormals();
  surfGeom.computeBoundingSphere();
  rebuildGradient();
}

// --- per-face aspect layer (024 / 053-1): грани flat-крашены по compass-экспозиции ----------
// Non-indexed (вершины не делятся между гранями) — иначе плоской заливки на грань не выйдет.
const gradGeom = new THREE.BufferGeometry();
const gradMesh = new THREE.Mesh(gradGeom, new THREE.MeshBasicMaterial({ vertexColors: true, side: THREE.DoubleSide }));
addLayer('aspect', gradMesh);
function aspectColor(a) {
  if (a < 0) return new THREE.Color(0x555b63); // flat -> нейтральный серый, не ложный север
  return new THREE.Color().setHSL((a % 360) / 360, 0.65, 0.5); // циклический пеленг -> hue
}
function rebuildGradient() {
  const V = D.surface.vertices, tris = D.surface.triangles, A = D.surface.aspect_deg;
  const z = activeZ();
  const p = new Float32Array(tris.length * 9), col = new Float32Array(tris.length * 9);
  for (let f = 0; f < tris.length; f++) {
    const c = aspectColor(A[f]);
    for (let k = 0; k < 3; k++) {
      const v = pos(V[tris[f][k]][0], V[tris[f][k]][1], z[tris[f][k]]), o = f * 9 + k * 3;
      p[o] = v.x; p[o + 1] = v.y; p[o + 2] = v.z;
      col[o] = c.r; col[o + 1] = c.g; col[o + 2] = c.b;
    }
  }
  gradGeom.setAttribute('position', new THREE.BufferAttribute(p, 3));
  gradGeom.setAttribute('color', new THREE.BufferAttribute(col, 3));
  gradGeom.computeBoundingSphere();
}

// --- TIN edges, split by type so each is its own colored layer -----------
function edgesByType(type, color, id) {
  const N = D.tin_nodes, Z = D.tin_node_z, pts = [];
  for (const e of D.tin_edges) {
    if (e.type !== type) continue;
    pts.push(pos(N[e.a][0], N[e.a][1], Z[e.a]), pos(N[e.b][0], N[e.b][1], Z[e.b]));
  }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  addLayer(id, new THREE.LineSegments(g, new THREE.LineBasicMaterial({ color })));
}
edgesByType(0, 0x7f8a99, 'edges');
edgesByType(1, 0xe8a33d, 'constr');
edgesByType(2, 0xe2483d, 'wall');

// --- sparse: contours, soundings, walls ----------------------------------
function buildContours() {
  const pts = [];
  for (const c of D.sparse.contours) { pts.push(pos(c.a[0], c.a[1], c.level), pos(c.b[0], c.b[1], c.level)); }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  addLayer('contours', new THREE.LineSegments(g, new THREE.LineBasicMaterial({ color: 0x5fd0c0 })));
}
// Круглый спрайт для точек (PointsMaterial по умолчанию рисует КВАДРАТЫ): прозрачные углы через alphaTest.
function discTexture() {
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const x = c.getContext('2d'); x.beginPath(); x.arc(32, 32, 30, 0, 2 * Math.PI); x.fillStyle = '#fff'; x.fill();
  return new THREE.CanvasTexture(c);
}
function buildSoundings() {
  const pts = [];
  for (const s of D.sparse.soundings) { pts.push(pos(s.x, s.y, s.depth)); }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  addLayer('sound', new THREE.Points(g, new THREE.PointsMaterial({ color: 0xffd24a, size: span * 0.004,
    map: discTexture(), transparent: true, alphaTest: 0.5, depthWrite: false })));
}
function buildWalls() {
  const pts = [];
  for (const w of D.sparse.walls) {
    for (let i = 0; i + 1 < w.length; i++) { pts.push(pos(w[i][0], w[i][1], refD), pos(w[i + 1][0], w[i + 1][1], refD)); }
  }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  const m = new THREE.LineBasicMaterial({ color: 0xe2483d });
  const wallLayer = layers['wall'];
  wallLayer.add(new THREE.LineSegments(g, m)); // co-locate with wall-edge layer toggle
}
buildContours();
buildSoundings();
buildWalls();

// --- truth as a wireframe grid -------------------------------------------
function buildTruth() {
  const T = D.truth, pts = [], idx = [];
  for (let j = 0; j < T.ny; j++) for (let i = 0; i < T.nx; i++) {
    const v = pos(T.x0 + i * T.dx, T.y0 + j * T.dy, T.z[j * T.nx + i]);
    pts.push(v.x, v.y, v.z);
  }
  for (let j = 0; j + 1 < T.ny; j++) for (let i = 0; i + 1 < T.nx; i++) {
    const a = j * T.nx + i, b = a + 1, c = a + T.nx;
    idx.push(a, b, a, c);
  }
  const g = new THREE.BufferGeometry();
  g.setAttribute('position', new THREE.Float32BufferAttribute(pts, 3));
  g.setIndex(idx);
  addLayer('truth', new THREE.LineSegments(g, new THREE.LineBasicMaterial({ color: 0x4a90d9, transparent: true, opacity: 0.5 })));
}
buildTruth();

// --- dynamic section: face-marching on the active display surface --------
// Mirrors src/contour_tin.cpp: edge canonicalized lo->hi by index, tie z<level "above",
// a straddling face yields exactly one segment. Naive recompute, plenty fast at this size.
function faceMarch(level) {
  const V = D.surface.vertices, tris = D.surface.triangles;
  const z = activeZ();
  const pts = [];
  for (const [a, b, c] of tris) {
    const idx = [a, b, c], cross = [];
    for (let k = 0; k < 3; k++) {
      let i0 = idx[k], i1 = idx[(k + 1) % 3];
      if ((z[i0] < level) === (z[i1] < level)) continue;
      const lo = Math.min(i0, i1), hi = Math.max(i0, i1);
      const t = (level - z[lo]) / (z[hi] - z[lo]);
      cross.push([V[lo][0] + t * (V[hi][0] - V[lo][0]), V[lo][1] + t * (V[hi][1] - V[lo][1])]);
    }
    if (cross.length === 2) { pts.push(pos(cross[0][0], cross[0][1], level), pos(cross[1][0], cross[1][1], level)); }
  }
  return pts;
}
const sectionMat = new THREE.LineBasicMaterial({ color: 0xff3b6b });
let section = new THREE.LineSegments(new THREE.BufferGeometry(), sectionMat);
addLayer('section', section);
function updateSection(level) {
  section.geometry.dispose();
  section.geometry = new THREE.BufferGeometry().setFromPoints(faceMarch(level));
}

// --- UI wiring ------------------------------------------------------------
function bindLayer(cb, id) {
  const el = document.getElementById(cb);
  const apply = () => { if (layers[id]) layers[id].visible = el.checked; };
  el.addEventListener('change', apply); apply();
}
bindLayer('ly-surface', 'surface'); bindLayer('ly-truth', 'truth'); bindLayer('ly-edges', 'edges');
bindLayer('ly-constr', 'constr'); bindLayer('ly-wall', 'wall'); bindLayer('ly-contours', 'contours');
bindLayer('ly-sound', 'sound'); bindLayer('ly-section', 'section'); bindLayer('ly-aspect', 'aspect');

document.getElementById('ly-conf').addEventListener('change', (e) => { tintConf = e.target.checked; rebuildSurface(); });
for (const r of document.querySelectorAll('input[name=surf]')) {
  r.addEventListener('change', (e) => { surfMode = e.target.value; rebuildSurface(); updateSection(+lvl.value); });
}

const lvl = document.getElementById('level');
lvl.min = (zmin + 0.05).toFixed(2); lvl.max = (zmax - 0.05).toFixed(2); lvl.step = '0.05'; lvl.value = refD.toFixed(2);
const lvlOut = document.getElementById('lvl');
lvl.addEventListener('input', () => { lvlOut.textContent = (+lvl.value).toFixed(2); updateSection(+lvl.value); });

const vexEl = document.getElementById('vexag'), vexOut = document.getElementById('vex');
vexEl.addEventListener('input', () => {
  vexag = +vexEl.value; vexOut.textContent = vexag;
  rebuildSurface(); rebuildAllStatic(); updateSection(+lvl.value);
});

// vexag change rebuilds vertical positions of every static layer
function rebuildAllStatic() {
  for (const id of ['edges', 'constr', 'wall', 'contours', 'sound', 'truth']) {
    if (layers[id]) scene.remove(layers[id]);
  }
  edgesByType(0, 0x7f8a99, 'edges'); edgesByType(1, 0xe8a33d, 'constr'); edgesByType(2, 0xe2483d, 'wall');
  buildContours(); buildSoundings(); buildWalls(); buildTruth();
  bindLayer('ly-truth', 'truth'); bindLayer('ly-edges', 'edges'); bindLayer('ly-constr', 'constr');
  bindLayer('ly-wall', 'wall'); bindLayer('ly-contours', 'contours'); bindLayer('ly-sound', 'sound');
}

// --- DDT toggle: swap the whole active dataset (DDT меняет ТОПОЛОГИЮ — диагонали, поэтому
// пересобираем индекс поверхности + рёбра + изобаты, не только z) ----------
const ddtCb = document.getElementById('ddt-toggle');
if (ddtCb) {
  if (!window.LEADLINE_VIEWER_DATA_DDT) { ddtCb.disabled = true; ddtCb.parentElement.style.opacity = 0.4; }
  ddtCb.addEventListener('change', (e) => {
    D = e.target.checked && window.LEADLINE_VIEWER_DATA_DDT ? window.LEADLINE_VIEWER_DATA_DDT
                                                           : window.LEADLINE_VIEWER_DATA;
    surfGeom.setIndex(D.surface.triangles.flat());
    rebuildSurface(); rebuildAllStatic(); updateSection(+lvl.value);
  });
}

// --- init + render loop ---------------------------------------------------
rebuildSurface();
lvlOut.textContent = (+lvl.value).toFixed(2);
updateSection(+lvl.value);
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});
(function animate() { requestAnimationFrame(animate); controls.update(); renderer.render(scene, camera); })();
