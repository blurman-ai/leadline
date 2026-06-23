// leadline viewer (052+085) — ЧИСТАЯ ВИЗУАЛИЗАЦИЯ, ОДНА рисовалка. Читает ТОЛЬКО window.LEADLINE_PROBE
// (probe_scene.js): пайплайн сам нарисовал ВСЮ сцену через probe — поверхность(и) + карту + отладку.
// Здесь только отображение: панель собирается из пришедшего, ничего не считаем (сечение реюзает
// face-marching контракт src/contour_tin.cpp). Старой рисовалки (viewer_data.js) больше нет.
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

const P = window.LEADLINE_PROBE;
if (!P) { throw new Error('probe_scene.js missing'); }

// --- scene (bbox probe-контракт: [xmin,ymin,xmax,ymax,zmin,zmax]) --------------------------------
const [xmin, ymin, xmax, ymax, zmin, zmax] = P.bbox;
const cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2, refD = (zmin + zmax) / 2;
const span = Math.max(xmax - xmin, ymax - ymin) || 1;
let vexag = 8;

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x11151c);
const camera = new THREE.PerspectiveCamera(50, innerWidth / innerHeight, 0.1, span * 50);
camera.position.set(span * 0.6, span * 0.7, span * 0.6);
const renderer = new THREE.WebGLRenderer({ canvas: document.getElementById('c'), antialias: true });
renderer.setPixelRatio(devicePixelRatio); renderer.setSize(innerWidth, innerHeight);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true; controls.zoomToCursor = true;
scene.add(new THREE.AmbientLight(0xffffff, 0.7));
const sun = new THREE.DirectionalLight(0xffffff, 0.8); sun.position.set(1, 2, 1.5); scene.add(sun);

function pos(x, y, depth) { return new THREE.Vector3(x - cx, (refD - depth) * vexag, -(y - cy)); }
function depthColor(d) {
  const t = zmax > zmin ? (d - zmin) / (zmax - zmin) : 0.5;
  return new THREE.Color().setHSL(0.58 - 0.45 * (1 - t), 0.55, 0.35 + 0.25 * (1 - t));
}
function disc() {
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const x = c.getContext('2d'); x.beginPath(); x.arc(32, 32, 30, 0, 2 * Math.PI); x.fillStyle = '#fff'; x.fill();
  return new THREE.CanvasTexture(c);
}
const discTex = disc();

// --- surface (пришла через probe; тумблер наив/геоморф/тальвег, сечение, conf, экспозиция) --------
const surfaces = P.surfaces || [];
let activeSurf = 0, surfMode = 'geomorph', tintConf = false;
const S = () => surfaces[activeSurf];
function activeZ() {
  const s = S();
  return surfMode === 'naive' ? s.z_naive : surfMode === 'thalweg' ? s.z_thalweg : s.z_geomorph;
}
const surfGeom = new THREE.BufferGeometry();
const surfMesh = new THREE.Mesh(surfGeom,
  new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.9 }));
scene.add(surfMesh);
const gradGeom = new THREE.BufferGeometry();
const gradMesh = new THREE.Mesh(gradGeom, new THREE.MeshBasicMaterial({ vertexColors: true, side: THREE.DoubleSide }));
gradMesh.visible = false; scene.add(gradMesh);

function rebuildSurface() {
  if (!S()) { return; }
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
  surfGeom.computeVertexNormals(); surfGeom.computeBoundingSphere(); rebuildAspect();
}
function rebuildAspect() {
  const s = S(); if (!s || !gradMesh.visible) { return; }
  const V = s.vertices, tris = s.triangles, A = s.aspect_deg, z = activeZ();
  const p = new Float32Array(tris.length * 9), col = new Float32Array(tris.length * 9);
  for (let f = 0; f < tris.length; f++) {
    const c = A[f] < 0 ? new THREE.Color(0x555b63) : new THREE.Color().setHSL((A[f] % 360) / 360, 0.65, 0.5);
    for (let k = 0; k < 3; k++) {
      const v = pos(V[tris[f][k]][0], V[tris[f][k]][1], z[tris[f][k]]), o = f * 9 + k * 3;
      p[o] = v.x; p[o + 1] = v.y; p[o + 2] = v.z; col[o] = c.r; col[o + 1] = c.g; col[o + 2] = c.b;
    }
  }
  gradGeom.setAttribute('position', new THREE.BufferAttribute(p, 3));
  gradGeom.setAttribute('color', new THREE.BufferAttribute(col, 3)); gradGeom.computeBoundingSphere();
}

const section = new THREE.LineSegments(new THREE.BufferGeometry(), new THREE.LineBasicMaterial({ color: 0xff3b6b }));
scene.add(section);
function updateSection(level) {
  const s = S(); section.geometry.dispose();
  if (!s) { section.geometry = new THREE.BufferGeometry(); return; }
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
  section.geometry = new THREE.BufferGeometry().setFromPoints(pts);
}

// --- probe layers: рендер всех kind из P.layers (одна рисовалка) ---------------------------------
function toVecs(pts) { return pts.map((p) => pos(p[0], p[1], p[2])); }
function buildPrim(kind, pr, color) {
  const v = toVecs(pr.pts);
  if (kind === 'points') return new THREE.Points(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.PointsMaterial({ color, size: (pr.size || 3) * span * 0.0012, map: discTex,
      transparent: true, alphaTest: 0.5, depthWrite: false }));
  if (kind === 'line') return new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color }));
  if (kind === 'polyline') return new THREE.Line(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color }));
  if (kind === 'arrow') {
    const g = new THREE.Group();
    for (let i = 0; i + 1 < v.length; i += 2) {
      const dir = v[i + 1].clone().sub(v[i]), len = dir.length() || 1e-6;
      g.add(new THREE.ArrowHelper(dir.normalize(), v[i], len, color.getHex(), len * 0.3, len * 0.2));
    }
    return g;
  }
  if (kind === 'faces') return new THREE.Mesh(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.MeshBasicMaterial({ color, transparent: true, opacity: 0.4, side: THREE.DoubleSide, depthWrite: false }));
  return new THREE.Group();
}
function buildLayer(ly) {
  const g = new THREE.Group();
  for (const pr of ly.prims) g.add(buildPrim(ly.kind, pr, new THREE.Color(pr.color || '#fff')));
  return g;
}

// default-видимость: карта (контуры/стены) — да; отладка/сетки/truth/соундинги — нет.
function defaultOn(ly) {
  return ly.name.startsWith('апскейл/') || ly.name === 'карта/контуры' || ly.name === 'карта/стены';
}
const groups = [];
for (const ly of (P.layers || [])) {
  const slash = ly.name.indexOf('/');
  groups.push({ ly, group: slash > 0 ? ly.name.slice(0, slash) : ly.name,
    sub: slash > 0 ? ly.name.slice(slash + 1) : ly.name, stage: ly.stage,
    color: (ly.prims[0] && ly.prims[0].color) || '#fff', obj: null, on: defaultOn(ly) });
}
const stageOn = {}; (P.stages || []).forEach((s) => { stageOn[s] = true; });
function applyLayers() { for (const g of groups) if (g.obj) g.obj.visible = g.on && stageOn[g.stage] !== false; }
function buildLayers() {
  for (const g of groups) { if (g.obj) scene.remove(g.obj); g.obj = buildLayer(g.ly); scene.add(g.obj); }
  applyLayers();
}

// --- camera fly-to / pick ------------------------------------------------------------------------
function tween(t1, c1) {
  const t0 = controls.target.clone(), c0 = camera.position.clone(), start = performance.now();
  (function step(now) {
    const k = Math.min(1, (now - start) / 600), e = k < 0.5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2;
    controls.target.lerpVectors(t0, t1, e); camera.position.lerpVectors(c0, c1, e); controls.update();
    if (k < 1) requestAnimationFrame(step);
  })(performance.now());
}
function flyTo(at, radius) {
  const target = pos(at[0], at[1], at[2]);
  const dir = camera.position.clone().sub(controls.target).normalize();
  tween(target, target.clone().add(dir.multiplyScalar(Math.max(radius * 2.5, span * 0.05))));
}
const ray = new THREE.Raycaster();
function pickPoint(ev) {
  const m = new THREE.Vector2((ev.clientX / innerWidth) * 2 - 1, -(ev.clientY / innerHeight) * 2 + 1);
  ray.setFromCamera(m, camera);
  const hit = ray.intersectObject(surfMesh, false)[0]; return hit ? hit.point : null;
}
renderer.domElement.addEventListener('dblclick', (ev) => {
  const p = pickPoint(ev); if (!p) return;
  const dir = camera.position.clone().sub(controls.target).normalize();
  tween(p, p.clone().add(dir.multiplyScalar(camera.position.distanceTo(controls.target))));
});

// --- единая панель ------------------------------------------------------------------------------
const panel = document.getElementById('panel');
function grp(title) {
  const d = document.createElement('div'); d.className = 'grp';
  const h = document.createElement('strong'); h.textContent = title; d.appendChild(h); return d;
}
function check(label, on, cb, color) {
  const l = document.createElement('label'), c = document.createElement('input');
  c.type = 'checkbox'; c.checked = on; c.addEventListener('change', () => cb(c.checked));
  l.appendChild(c);
  if (color) { const sw = document.createElement('span'); sw.className = 'sw'; sw.style.background = color; l.appendChild(sw); }
  l.appendChild(document.createTextNode(' ' + label)); return l;
}
function radio(name, val, label, on, cb) {
  const l = document.createElement('label'), r = document.createElement('input');
  r.type = 'radio'; r.name = name; r.value = val; r.checked = on;
  r.addEventListener('change', () => { if (r.checked) cb(val); });
  l.appendChild(r); l.appendChild(document.createTextNode(' ' + label)); return l;
}

function buildPanel() {
  if (surfaces.length) {
    const b = grp('Поверхность');
    b.appendChild(radio('surf', 'naive', 'наив (P1)', false, (v) => setMode(v)));
    b.appendChild(radio('surf', 'geomorph', 'геоморф', true, (v) => setMode(v)));
    b.appendChild(radio('surf', 'thalweg', 'тальвег', false, (v) => setMode(v)));
    if (surfaces.length > 1) b.appendChild(check('DDT (диагонали вдоль фич)', false,
      (on) => { activeSurf = on ? 1 : 0; rebuildSurface(); updateSection(+lvl.value); }));
    b.appendChild(check('показывать поверхность', true, (on) => { surfMesh.visible = on; }));
    b.appendChild(check('тонировать по confidence', false, (on) => { tintConf = on; rebuildSurface(); }));
    b.appendChild(check('экспозиция граней', false, (on) => { gradMesh.visible = on; rebuildAspect(); }));
    panel.appendChild(b);
  }
  panel.appendChild(secGrp());
  panel.appendChild(vexGrp());
  if ((P.stages || []).length) {
    const b = grp('Стадии');
    for (const s of P.stages) b.appendChild(check(s, true, (on) => { stageOn[s] = on; applyLayers(); }));
    panel.appendChild(b);
  }
  buildLayerTree();
  buildLandmarks();
  buildFeedback();
}
function setMode(v) { surfMode = v; rebuildSurface(); updateSection(+lvl.value); }

function buildLayerTree() {
  const tree = grp('Слои (нарисованы пайплайном)');
  const byGroup = {};
  for (const g of groups) (byGroup[g.group] ||= []).push(g);
  for (const gname of Object.keys(byGroup)) {
    const h = document.createElement('div'); h.style.cssText = 'margin:6px 0 2px;color:#9fb0c0;font-weight:600';
    h.textContent = gname; tree.appendChild(h);
    for (const g of byGroup[gname]) tree.appendChild(check(g.sub, g.on, (on) => { g.on = on; applyLayers(); }, g.color));
  }
  panel.appendChild(tree);
}
function buildLandmarks() {
  if (!(P.landmarks || []).length) return;
  const b = grp('Лети сюда'), sel = document.createElement('select');
  sel.style.width = '100%'; sel.innerHTML = '<option value="-1">— ориентир —</option>';
  P.landmarks.forEach((l, i) => { sel.innerHTML += `<option value="${i}">${l.name}</option>`; });
  sel.addEventListener('change', () => { const i = +sel.value; if (i >= 0) flyTo(P.landmarks[i].at, P.landmarks[i].radius); });
  b.appendChild(sel); panel.appendChild(b);
}
function buildFeedback() {
  const b = grp('Обратная связь');
  const st = document.createElement('div'); st.textContent = 'Shift+клик по поверхности — заметка'; b.appendChild(st);
  renderer.domElement.addEventListener('click', (ev) => {
    if (!ev.shiftKey) return;
    const p = pickPoint(ev); if (!p) return;
    const world = [p.x + cx, cy - p.z, refD - p.y / vexag];
    const note = prompt('Заметка к точке (мировые ' + world.map((n) => n.toFixed(1)).join(', ') + '):');
    if (note === null) return;
    const rec = { x: world[0], y: world[1], depth: world[2], note };
    fetch('/feedback', { method: 'POST', body: JSON.stringify(rec) })
      .then((r) => { st.textContent = r.ok ? 'feedback -> feedback.json' : 'нет эндпоинта — в буфере'; })
      .catch(() => { navigator.clipboard?.writeText(JSON.stringify(rec)); st.textContent = 'нет сервера — JSON в буфере'; });
  });
  panel.appendChild(b);
}

function secGrp() {
  const d = grp('Сечение L = '); const span2 = document.createElement('span'); span2.id = 'lvl';
  d.querySelector('strong').appendChild(span2); d.querySelector('strong').appendChild(document.createTextNode(' м'));
  const r = document.createElement('input'); r.type = 'range'; r.id = 'level'; d.appendChild(r); return d;
}
function vexGrp() {
  const d = grp('Вертикаль ×'); const s = document.createElement('span'); s.id = 'vex'; s.textContent = '8';
  d.querySelector('strong').appendChild(s);
  const r = document.createElement('input'); r.type = 'range'; r.id = 'vexag'; r.min = '1'; r.max = '30'; r.value = '8';
  d.appendChild(r); return d;
}

// --- init --------------------------------------------------------------------------------------
buildPanel();
buildLayers();
const lvl = document.getElementById('level'), lvlOut = document.getElementById('lvl');
lvl.min = (zmin + 0.05).toFixed(2); lvl.max = (zmax - 0.05).toFixed(2); lvl.step = '0.05'; lvl.value = refD.toFixed(2);
lvl.addEventListener('input', () => { lvlOut.textContent = (+lvl.value).toFixed(2); updateSection(+lvl.value); });
const vexEl = document.getElementById('vexag'), vexOut = document.getElementById('vex');
vexEl.addEventListener('input', () => {
  vexag = +vexEl.value; vexOut.textContent = vexag; rebuildSurface(); updateSection(+lvl.value); buildLayers();
});

rebuildSurface();
lvlOut.textContent = (+lvl.value).toFixed(2);
updateSection(+lvl.value);
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); renderer.setSize(innerWidth, innerHeight);
});
(function animate() { requestAnimationFrame(animate); controls.update(); renderer.render(scene, camera); })();
