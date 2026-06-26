// leadline gallery viewer (106) — ОТДЕЛЬНО от viewer.js (052), не модифицирует его. Пикер карт +
// та же generic probe-рисовалка (surfaces/grids/layers) + интерактивный разрез по двум кликам.
// Чистая визуализация: глубину разреза читаем из наив-дисплей-меша (sampleProfile), не считаем геометрию.
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';
import { sampleProfile, sampleAt } from './profile_sample.js';

const MAN = window.LEADLINE_MANIFEST || [];

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x11151c);
const camera = new THREE.PerspectiveCamera(50, innerWidth / innerHeight, 0.1, 1e7);
const renderer = new THREE.WebGLRenderer({ canvas: document.getElementById('c'), antialias: true });
renderer.setPixelRatio(devicePixelRatio); renderer.setSize(innerWidth, innerHeight);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true; controls.zoomToCursor = true;
scene.add(new THREE.AmbientLight(0xffffff, 0.7));
const sun = new THREE.DirectionalLight(0xffffff, 0.8); sun.position.set(1, 2, 1.5); scene.add(sun);

let V = { cx: 0, cy: 0, refD: 0, span: 1, zmin: 0, zmax: 1 };
let vexag = 8;
function pos(x, y, depth) { return new THREE.Vector3(x - V.cx, (V.refD - depth) * vexag, -(y - V.cy)); }
function worldOf(p) { return { x: p.x + V.cx, y: V.cy - p.z }; } // обратное к pos() (x,y); глубину пересэмплим
function depthColor(d) {
  const t = V.zmax > V.zmin ? (d - V.zmin) / (V.zmax - V.zmin) : 0.5;
  return new THREE.Color().setHSL(0.58 - 0.45 * (1 - t), 0.55, 0.35 + 0.25 * (1 - t));
}
const discTex = (() => {
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const x = c.getContext('2d'); x.beginPath(); x.arc(32, 32, 30, 0, 2 * Math.PI); x.fillStyle = '#fff'; x.fill();
  return new THREE.CanvasTexture(c);
})();
const split = (n) => { const i = n.indexOf('/'); return i > 0 ? [n.slice(0, i), n.slice(i + 1)] : [n, n]; };

// Гладкие нормали: наив-меш гранёный (по 3 вершины на грань), плоское затенение даёт «мятую бумагу».
// Усредняем нормали по СОВПАДАЮЩИМ мировым позициям (общие углы соседних граней) -> Gouraud-сглаживание.
// Геометрию НЕ меняем (только освещение); сам наив остаётся для разреза/паритета.
function smoothNormals(geom, s) {
  const P = geom.attributes.position.array, idx = geom.index.array, Vt = s.vertices, z = s.z;
  const acc = new Float32Array(P.length);
  const a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3(), cb = new THREE.Vector3(), ab = new THREE.Vector3();
  for (let f = 0; f < idx.length; f += 3) {
    const i0 = idx[f], i1 = idx[f + 1], i2 = idx[f + 2];
    a.fromArray(P, i0 * 3); b.fromArray(P, i1 * 3); c.fromArray(P, i2 * 3);
    cb.subVectors(c, b); ab.subVectors(a, b); cb.cross(ab); // площадь-взвешенная нормаль грани
    for (const vi of [i0, i1, i2]) { acc[vi * 3] += cb.x; acc[vi * 3 + 1] += cb.y; acc[vi * 3 + 2] += cb.z; }
  }
  const byPos = new Map();
  for (let i = 0; i < Vt.length; i++) {
    const k = Vt[i][0] + ',' + Vt[i][1] + ',' + z[i]; let g = byPos.get(k); if (!g) byPos.set(k, g = []); g.push(i);
  }
  const nrm = new Float32Array(P.length);
  for (const verts of byPos.values()) {
    let nx = 0, ny = 0, nz = 0;
    for (const vi of verts) { nx += acc[vi * 3]; ny += acc[vi * 3 + 1]; nz += acc[vi * 3 + 2]; }
    const l = Math.hypot(nx, ny, nz) || 1; nx /= l; ny /= l; nz /= l;
    for (const vi of verts) { nrm[vi * 3] = nx; nrm[vi * 3 + 1] = ny; nrm[vi * 3 + 2] = nz; }
  }
  geom.setAttribute('normal', new THREE.BufferAttribute(nrm, 3));
}

// --- entities (per chart; rebuilt on switch) ---------------------------------------------------
let entries = [], surfEntries = [], naiveSurf = null;
function disposeObj(o) { o.geometry?.dispose?.(); scene.remove(o); }

function makeSurfaceEntry(s, on) {
  const geom = new THREE.BufferGeometry();
  const mesh = new THREE.Mesh(geom,
    new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.9 }));
  scene.add(mesh);
  const rebuild = () => {
    geom.setIndex(s.triangles.flat());
    const Vt = s.vertices, z = s.z, p = new Float32Array(Vt.length * 3), col = new Float32Array(Vt.length * 3);
    for (let i = 0; i < Vt.length; i++) {
      const v = pos(Vt[i][0], Vt[i][1], z[i]); p[i * 3] = v.x; p[i * 3 + 1] = v.y; p[i * 3 + 2] = v.z;
      const c = depthColor(z[i]); col[i * 3] = c.r; col[i * 3 + 1] = c.g; col[i * 3 + 2] = c.b;
    }
    geom.setAttribute('position', new THREE.BufferAttribute(p, 3));
    geom.setAttribute('color', new THREE.BufferAttribute(col, 3));
    smoothNormals(geom, s); geom.computeBoundingSphere();
  };
  rebuild();
  const [group, sub] = split(s.name);
  const e = { group, sub, obj: mesh, on, color: null, rebuild, surf: s };
  surfEntries.push(e); return e;
}
function toVecs(pts) { return pts.map((p) => pos(p[0], p[1], p[2])); }
function buildPrim(kind, pr, color) {
  const v = toVecs(pr.pts);
  if (kind === 'points') return new THREE.Points(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.PointsMaterial({ color, size: (pr.size || 3) * V.span * 0.0012, map: discTex,
      transparent: true, alphaTest: 0.5, depthWrite: false }));
  if (kind === 'line') return new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color, depthTest: false, transparent: true }));
  if (kind === 'polyline') return new THREE.Line(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color, depthTest: false, transparent: true }));
  if (kind === 'faces') return new THREE.Mesh(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.MeshBasicMaterial({ color, transparent: true, opacity: 0.4, side: THREE.DoubleSide, depthWrite: false }));
  return new THREE.Group();
}
function buildLayerObj(ly) {
  const g = new THREE.Group();
  for (const pr of ly.prims) g.add(buildPrim(ly.kind, pr, new THREE.Color(pr.color || '#fff')));
  return g;
}
function layerOn(name) {
  return name === 'карта/контуры' || name === 'карта/стены' || name === 'карта/причал' ||
    name === 'карта/соундинги-ямы' || name === 'карта/соундинги-банки';
}
function makeLayerEntry(ly) {
  let obj = buildLayerObj(ly); scene.add(obj);
  const [group, sub] = split(ly.name);
  const e = { group, sub, obj, on: layerOn(ly.name), color: (ly.prims[0] && ly.prims[0].color) || '#fff' };
  e.rebuild = () => { scene.remove(e.obj); e.obj = buildLayerObj(ly); scene.add(e.obj); };
  return e;
}
function gridToSurf(g) {
  const vertices = [], z = [], triangles = [];
  for (let j = 0; j < g.ny; j++) for (let i = 0; i < g.nx; i++) {
    vertices.push([g.x0 + i * g.dx, g.y0 + j * g.dy]); z.push(g.z[j * g.nx + i]);
  }
  for (let j = 0; j + 1 < g.ny; j++) for (let i = 0; i + 1 < g.nx; i++) {
    const a = j * g.nx + i; triangles.push([a, a + 1, a + g.nx], [a + 1, a + 1 + g.nx, a + g.nx]);
  }
  return { name: g.name, vertices, triangles, z };
}
function applyVis() { for (const e of entries) e.obj.visible = e.on; }
function rebuildAll() { for (const e of entries) e.rebuild(); drawProfile3D(); applyVis(); }

// --- chart switching ---------------------------------------------------------------------------
function clearScene() {
  for (const e of entries) disposeObj(e.obj);
  entries = []; surfEntries = []; naiveSurf = null; clearProfile();
}
function loadProbe(P) {
  clearScene();
  const [xmin, ymin, xmax, ymax, zmin, zmax] = P.bbox;
  V = { cx: (xmin + xmax) / 2, cy: (ymin + ymax) / 2, refD: (zmin + zmax) / 2,
    span: Math.max(xmax - xmin, ymax - ymin) || 1, zmin, zmax };
  // Авто-вертикаль: фикс. ×8 делает мелкую гавань плоской, а глубокий offshore — шипами. Нормируем рельеф
  // под ~18% горизонт. охвата, чтобы форма читалась на ЛЮБОЙ карте (автор крутит её для контроля формы).
  vexag = Math.max(2, Math.min(80, Math.round((0.18 * V.span) / ((zmax - zmin) || 1))));
  camera.far = V.span * 50; camera.position.set(V.span * 0.6, V.span * 0.7, V.span * 0.6);
  camera.updateProjectionMatrix(); controls.target.set(0, 0, 0); controls.update();
  for (const g of (P.grids || [])) entries.push(makeSurfaceEntry(gridToSurf(g), false));
  for (const s of (P.surfaces || [])) {
    entries.push(makeSurfaceEntry(s, false)); if (s.name === 'поверхность/наив') naiveSurf = s;
  }
  if (!naiveSurf && surfEntries.length) naiveSurf = surfEntries[0].surf;
  for (const ly of (P.layers || [])) entries.push(makeLayerEntry(ly));
  surfEntries.forEach((e, i) => { e.on = (e.surf === naiveSurf) || (naiveSurf === null && i === 0); }); // наив виден по умолчанию
  buildPanel(); applyVis(); rebuildAll();
}
const loadedCells = {};
function loadCell(cell) {
  const got = () => loadProbe(window.LEADLINE_GALLERY[cell]);
  if (window.LEADLINE_GALLERY && window.LEADLINE_GALLERY[cell]) { got(); return; }
  window.LEADLINE_GALLERY = window.LEADLINE_GALLERY || {};
  if (loadedCells[cell]) return;
  loadedCells[cell] = true;
  const sc = document.createElement('script'); sc.src = 'gallery/' + cell + '.js';
  sc.onload = got;
  sc.onerror = () => { loadedCells[cell] = false; setStatus('ошибка загрузки ' + cell); };
  document.head.appendChild(sc);
}

// --- interactive two-click profile -------------------------------------------------------------
const ray = new THREE.Raycaster();
const profGroup = new THREE.Group(); scene.add(profGroup);
let profMode = false, ptA = null, ptB = null, lastProf = [];
function pickSurface(ev) {
  const m = new THREE.Vector2((ev.clientX / innerWidth) * 2 - 1, -(ev.clientY / innerHeight) * 2 + 1);
  ray.setFromCamera(m, camera);
  const meshes = surfEntries.filter((e) => e.obj.visible).map((e) => e.obj);
  const hit = ray.intersectObjects(meshes, false)[0]; return hit ? hit.point : null;
}
function clearProfile() { ptA = ptB = null; lastProf = []; while (profGroup.children.length) profGroup.remove(profGroup.children[0]); drawInset([]); }
function marker(w, depth, col) {
  const s = new THREE.Mesh(new THREE.SphereGeometry(V.span * 0.006, 12, 12), new THREE.MeshBasicMaterial({ color: col }));
  s.position.copy(pos(w.x, w.y, depth)); profGroup.add(s);
}
function drawProfile3D() {
  // 3D-линия разреза следует по дну (наив-глубина в каждом сэмпле), пересобирается при смене вертикали.
  while (profGroup.children.length) profGroup.remove(profGroup.children[0]);
  if (!ptA) return;
  marker(ptA, sampleAt(naiveSurf, ptA.x, ptA.y) ?? V.refD, 0x33ff99);
  if (!ptB) return;
  marker(ptB, sampleAt(naiveSurf, ptB.x, ptB.y) ?? V.refD, 0xff3b6b);
  const pts = lastProf.map((s) => pos(s.wx, s.wy, s.depth));
  if (pts.length > 1) profGroup.add(new THREE.Line(new THREE.BufferGeometry().setFromPoints(pts),
    new THREE.LineBasicMaterial({ color: 0xff3b6b, depthTest: false, transparent: true })));
}
function onProfileClick(w) {
  if (ptA && ptB) clearProfile();
  if (!ptA) { ptA = w; }
  else { ptB = w; lastProf = naiveSurf ? sampleProfile(naiveSurf, ptA.x, ptA.y, ptB.x, ptB.y, 200) : []; drawInset(lastProf); }
  drawProfile3D();
}
const inset = document.getElementById('inset'), ictx = inset.getContext('2d');
function drawInset(prof) {
  ictx.clearRect(0, 0, inset.width, inset.height);
  ictx.fillStyle = '#0d1117'; ictx.fillRect(0, 0, inset.width, inset.height);
  ictx.fillStyle = '#9fb0c0'; ictx.font = '11px system-ui';
  if (!prof.length) { ictx.fillText('разрез: режим «разрез» -> клик A, клик B', 10, 20); return; }
  const W = inset.width, H = inset.height, mL = 38, mB = 22, mT = 12, mR = 8;
  let dmin = Infinity, dmax = -Infinity, lmax = prof[prof.length - 1].dist || 1;
  for (const s of prof) { dmin = Math.min(dmin, s.depth); dmax = Math.max(dmax, s.depth); }
  if (dmax - dmin < 1e-6) dmax = dmin + 1;
  const X = (d) => mL + (d / lmax) * (W - mL - mR);
  const Y = (z) => mT + ((z - dmin) / (dmax - dmin)) * (H - mT - mB); // глубже = ниже
  ictx.strokeStyle = '#2c3744'; ictx.beginPath(); ictx.moveTo(mL, mT); ictx.lineTo(mL, H - mB); ictx.lineTo(W - mR, H - mB); ictx.stroke();
  ictx.strokeStyle = '#ff3b6b'; ictx.beginPath();
  prof.forEach((s, i) => { const x = X(s.dist), y = Y(s.depth); i ? ictx.lineTo(x, y) : ictx.moveTo(x, y); });
  ictx.stroke();
  ictx.fillStyle = '#9fb0c0';
  ictx.fillText(dmin.toFixed(1) + ' м', 2, Y(dmin) + 4); ictx.fillText(dmax.toFixed(1) + ' м', 2, Y(dmax) + 4);
  ictx.fillText(Math.round(lmax) + ' м', W - 46, H - 8);
  ictx.fillText('разрез (глубина vs расстояние) — ' + prof.length + ' проб', mL + 6, 12);
}
renderer.domElement.addEventListener('click', (ev) => {
  if (!profMode) return;
  const p = pickSurface(ev); if (!p) { setStatus('клик мимо поверхности — целься в дно'); return; }
  setStatus(''); onProfileClick(worldOf(p));
});

// --- panel -------------------------------------------------------------------------------------
const panel = document.getElementById('panel');
let statusEl = null;
function setStatus(t) { if (statusEl) statusEl.textContent = t; }
function grp(title) {
  const d = document.createElement('div'); d.className = 'grp';
  const h = document.createElement('strong'); h.textContent = title; d.appendChild(h); panel.appendChild(d); return d;
}
function check(label, on, cb, color) {
  const l = document.createElement('label'), c = document.createElement('input');
  c.type = 'checkbox'; c.checked = on; c.addEventListener('change', () => cb(c.checked)); l.appendChild(c);
  if (color) { const sw = document.createElement('span'); sw.className = 'sw'; sw.style.background = color; l.appendChild(sw); }
  l.appendChild(document.createTextNode(' ' + label)); return l;
}
function buildPanel() {
  panel.innerHTML = '<h1>leadline gallery</h1>';
  const pg = grp('Карта (' + MAN.length + ')');
  const sel = document.createElement('select');
  for (const m of MAN) { const o = document.createElement('option'); o.value = m.cell; o.textContent = m.cell + ' (' + m.faces + ')'; sel.appendChild(o); }
  sel.value = curCell; sel.addEventListener('change', () => { curCell = sel.value; loadCell(curCell); });
  pg.appendChild(sel);

  const cg = grp('Разрез по двум кликам');
  const btn = document.createElement('button'); btn.textContent = 'режим «разрез»: выкл';
  btn.addEventListener('click', () => { profMode = !profMode; btn.textContent = 'режим «разрез»: ' + (profMode ? 'ВКЛ' : 'выкл'); btn.classList.toggle('active', profMode); });
  const clr = document.createElement('button'); clr.textContent = 'очистить разрез'; clr.addEventListener('click', clearProfile);
  cg.appendChild(btn); cg.appendChild(clr);
  statusEl = document.createElement('div'); statusEl.style.cssText = 'color:#9fb0c0;margin-top:4px'; cg.appendChild(statusEl);

  const vg = grp('Вертикаль ×' + vexag);
  const vex = document.createElement('input'); vex.type = 'range'; vex.min = '1'; vex.max = '80'; vex.value = String(vexag);
  vex.addEventListener('input', () => { vexag = +vex.value; vg.querySelector('strong').textContent = 'Вертикаль ×' + vexag; rebuildAll(); });
  vg.appendChild(vex);
  const wg = grp('Вид поверхности');
  wg.appendChild(check('каркас (wireframe)', false, (on) => { for (const e of surfEntries) e.obj.material.wireframe = on; }));

  const tree = grp('Слои');
  const byGroup = {};
  for (const e of entries) (byGroup[e.group] ||= []).push(e);
  for (const gname of Object.keys(byGroup)) {
    const h = document.createElement('div'); h.style.cssText = 'margin:6px 0 2px;color:#9fb0c0;font-weight:600';
    h.textContent = gname; tree.appendChild(h);
    for (const e of byGroup[gname]) tree.appendChild(check(e.sub, e.on, (on) => { e.on = on; applyVis(); }, e.color));
  }
}

// --- init --------------------------------------------------------------------------------------
let curCell = MAN.length ? MAN[0].cell : '';
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); renderer.setSize(innerWidth, innerHeight);
});
if (curCell) loadCell(curCell);
(function animate() { requestAnimationFrame(animate); controls.update(); renderer.render(scene, camera); })();
