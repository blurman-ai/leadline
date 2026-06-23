// leadline interactive viewer (052+085) — ЧИСТАЯ ВИЗУАЛИЗАЦИЯ. Читает ТОЛЬКО window.LEADLINE_PROBE
// (probe_scene.js): пайплайн сам нарисовал ВСЮ сцену через probe (085) — поверхность(и) + карту +
// отладку. Здесь — сцена + поверхность (тумблер наив/геоморф/тальвег, сечение, vexag, confidence,
// экспозиция); слои/стадии/ориентиры/пик строит probe.js в ту же панель. Геометрию не считаем
// (сечение реюзает face-marching контракт src/contour_tin.cpp).
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';
import { initProbe } from './probe.js';

const P = window.LEADLINE_PROBE;
if (!P) { throw new Error('probe_scene.js missing'); }

// --- scene setup (bbox probe-контракт: [xmin,ymin,xmax,ymax,zmin,zmax]) -----------------------
const [xmin, ymin, xmax, ymax, zmin, zmax] = P.bbox;
const cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2, refD = (zmin + zmax) / 2;
const span = Math.max(xmax - xmin, ymax - ymin) || 1;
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
  return new THREE.Color().setHSL(0.58 - 0.45 * (1 - t), 0.55, 0.35 + 0.25 * (1 - t));
}
function discTexture() {
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const x = c.getContext('2d'); x.beginPath(); x.arc(32, 32, 30, 0, 2 * Math.PI); x.fillStyle = '#fff'; x.fill();
  return new THREE.CanvasTexture(c);
}

// --- surface(s): пришли через probe (P.surfaces) -------------------------------------------------
const surfaces = P.surfaces || [];
let activeSurf = 0, surfMode = 'naive', tintConf = false;
function S() { return surfaces[activeSurf]; }
function activeZ() {
  const s = S();
  return surfMode === 'geomorph' ? s.z_geomorph : surfMode === 'thalweg' ? s.z_thalweg : s.z_naive;
}

const surfGeom = new THREE.BufferGeometry();
const surfMat = new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.9 });
const surfMesh = new THREE.Mesh(surfGeom, surfMat);
scene.add(surfMesh);

const gradGeom = new THREE.BufferGeometry();
const gradMesh = new THREE.Mesh(gradGeom, new THREE.MeshBasicMaterial({ vertexColors: true, side: THREE.DoubleSide }));
gradMesh.visible = false;
scene.add(gradMesh);
function aspectColor(a) {
  if (a < 0) return new THREE.Color(0x555b63);
  return new THREE.Color().setHSL((a % 360) / 360, 0.65, 0.5);
}

function rebuildSurface() {
  if (!S()) return;
  surfGeom.setIndex(S().triangles.flat());
  const V = S().vertices, C = S().confidence, z = activeZ();
  const p = new Float32Array(V.length * 3), col = new Float32Array(V.length * 3);
  for (let i = 0; i < V.length; i++) {
    const v = pos(V[i][0], V[i][1], z[i]);
    p[i * 3] = v.x; p[i * 3 + 1] = v.y; p[i * 3 + 2] = v.z;
    const c = depthColor(z[i]), k = tintConf ? Math.max(0.12, C[i]) : 1.0;
    col[i * 3] = c.r * k; col[i * 3 + 1] = c.g * k; col[i * 3 + 2] = c.b * k;
  }
  surfGeom.setAttribute('position', new THREE.BufferAttribute(p, 3));
  surfGeom.setAttribute('color', new THREE.BufferAttribute(col, 3));
  surfGeom.computeVertexNormals(); surfGeom.computeBoundingSphere();
  rebuildAspect();
}

function rebuildAspect() {
  const s = S(); if (!s) return;
  const V = s.vertices, tris = s.triangles, A = s.aspect_deg, z = activeZ();
  const p = new Float32Array(tris.length * 9), col = new Float32Array(tris.length * 9);
  for (let f = 0; f < tris.length; f++) {
    const c = aspectColor(A[f]);
    for (let k = 0; k < 3; k++) {
      const v = pos(V[tris[f][k]][0], V[tris[f][k]][1], z[tris[f][k]]), o = f * 9 + k * 3;
      p[o] = v.x; p[o + 1] = v.y; p[o + 2] = v.z; col[o] = c.r; col[o + 1] = c.g; col[o + 2] = c.b;
    }
  }
  gradGeom.setAttribute('position', new THREE.BufferAttribute(p, 3));
  gradGeom.setAttribute('color', new THREE.BufferAttribute(col, 3));
  gradGeom.computeBoundingSphere();
}

// --- dynamic section: face-marching on active surface (контракт contour_tin.cpp) -----------------
const section = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xff3b6b }));
scene.add(section);
function faceMarch(level) {
  const s = S(); if (!s) return [];
  const V = s.vertices, tris = s.triangles, z = activeZ(), pts = [];
  for (const [a, b, c] of tris) {
    const idx = [a, b, c], cross = [];
    for (let k = 0; k < 3; k++) {
      const i0 = idx[k], i1 = idx[(k + 1) % 3];
      if ((z[i0] < level) === (z[i1] < level)) continue;
      const lo = Math.min(i0, i1), hi = Math.max(i0, i1), t = (level - z[lo]) / (z[hi] - z[lo]);
      cross.push([V[lo][0] + t * (V[hi][0] - V[lo][0]), V[lo][1] + t * (V[hi][1] - V[lo][1])]);
    }
    if (cross.length === 2) pts.push(pos(cross[0][0], cross[0][1], level), pos(cross[1][0], cross[1][1], level));
  }
  return pts;
}
function updateSection(level) {
  section.geometry.dispose();
  section.geometry = new THREE.BufferGeometry().setFromPoints(faceMarch(level));
}

// --- UI: построить панель поверхности динамически (одна панель; слои добавит probe.js) -----------
const panel = document.getElementById('panel');
function buildSurfaceUI() {
  if (!surfaces.length) { return; }
  const box = document.createElement('div');
  box.innerHTML = '<strong>Поверхность</strong>';
  for (const [val, label] of [['naive', 'наив (P1)'], ['geomorph', 'геоморф'], ['thalweg', 'тальвег']]) {
    const l = document.createElement('label');
    l.innerHTML = `<input type="radio" name="surf" value="${val}"${val === 'naive' ? ' checked' : ''}/> ${label}`;
    box.appendChild(l);
  }
  if (surfaces.length > 1) {
    box.appendChild(toggle('DDT (диагонали вдоль фич)', false, (on) => {
      activeSurf = on ? 1 : 0; rebuildSurface(); updateSection(+lvl.value);
    }));
  }
  box.appendChild(toggle('показывать поверхность', true, (on) => { surfMesh.visible = on; }));
  box.appendChild(toggle('тонировать по confidence', false, (on) => { tintConf = on; rebuildSurface(); }));
  box.appendChild(toggle('экспозиция граней', false, (on) => { gradMesh.visible = on; }));
  panel.insertBefore(box, panel.querySelector('.grp')); // «Поверхность» наверх, перед Сечением
  box.querySelectorAll('input[name=surf]').forEach((r) =>
    r.addEventListener('change', (e) => { surfMode = e.target.value; rebuildSurface(); updateSection(+lvl.value); }));
}
function toggle(label, on, cb) {
  const l = document.createElement('label');
  const c = document.createElement('input'); c.type = 'checkbox'; c.checked = on;
  c.addEventListener('change', () => cb(c.checked));
  l.appendChild(c); l.appendChild(document.createTextNode(' ' + label));
  return l;
}

const lvl = document.getElementById('level'), lvlOut = document.getElementById('lvl');
lvl.min = (zmin + 0.05).toFixed(2); lvl.max = (zmax - 0.05).toFixed(2); lvl.step = '0.05'; lvl.value = refD.toFixed(2);
lvl.addEventListener('input', () => { lvlOut.textContent = (+lvl.value).toFixed(2); updateSection(+lvl.value); });
const vexEl = document.getElementById('vexag'), vexOut = document.getElementById('vex');
vexEl.addEventListener('input', () => {
  vexag = +vexEl.value; vexOut.textContent = vexag; rebuildSurface(); updateSection(+lvl.value);
  if (window.__probeRelayout) window.__probeRelayout();
});

// --- probe overlay: слои/стадии/ориентиры/пик в ту же панель ------------------------------------
buildSurfaceUI();
initProbe({
  scene, camera, controls, pos, span, surfaceMesh: surfMesh, disc: discTexture, dom: renderer.domElement,
  panelEl: panel, worldFromScene: (v) => [v.x + cx, cy - v.z, refD - v.y / vexag],
});

// --- init + render loop --------------------------------------------------------------------------
rebuildSurface();
lvlOut.textContent = (+lvl.value).toFixed(2);
updateSection(+lvl.value);
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); renderer.setSize(innerWidth, innerHeight);
});
(function animate() { requestAnimationFrame(animate); controls.update(); renderer.render(scene, camera); })();
