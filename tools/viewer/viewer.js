// leadline viewer (052+085) — PURE VISUALIZATION, ONE generic renderer. Reads window.LEADLINE_PROBE
// and renders a LIST of named entities added by CODE: surfaces (P.surfaces) and layers
// (P.layers) — each a separate layer-checkbox in a single flat tree (by group from name "group/label").
// No feature hardcode: what code drew — that is in the menu. Section/vertical — global. We don't compute
// geometry (section reuses face-marching contract src/contour_tin.cpp).
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

const P = window.LEADLINE_PROBE;
if (!P) { throw new Error('probe_scene.js missing'); }

const [xmin, ymin, xmax, ymax, zmin, zmax] = P.bbox; // probe contract
const cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2, refD = (zmin + zmax) / 2;
const span = Math.max(xmax - xmin, ymax - ymin) || 1;
let vexag = 8, curLevel = refD;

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
const discTex = (() => {
  const c = document.createElement('canvas'); c.width = c.height = 64;
  const x = c.getContext('2d'); x.beginPath(); x.arc(32, 32, 30, 0, 2 * Math.PI); x.fillStyle = '#fff'; x.fill();
  return new THREE.CanvasTexture(c);
})();
const split = (name) => { const i = name.indexOf('/'); return i > 0 ? [name.slice(0, i), name.slice(i + 1)] : [name, name]; };

// --- entries: each named code entity = one record = one checkbox --------------------------
const entries = [];      // {group, sub, obj, on, stage, rebuild, surf?}
const surfEntries = [];  // subset of surfaces (for section)

function makeSurfaceEntry(s) {
  const geom = new THREE.BufferGeometry();
  // s.color set -> flat tint, semi-transparent: identity over terrain-reading, so two overlapping
  // sheets (before vs after) are told apart at a glance. Unset -> colour by depth, as always.
  const tint = s.color ? new THREE.Color(s.color) : null;
  const mesh = new THREE.Mesh(geom, tint
    ? new THREE.MeshStandardMaterial({ color: tint, side: THREE.DoubleSide, roughness: 0.9,
        transparent: true, opacity: 0.6 })
    : new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.9 }));
  scene.add(mesh);
  const rebuild = () => {
    geom.setIndex(s.triangles.flat());
    const V = s.vertices, z = s.z, p = new Float32Array(V.length * 3), col = new Float32Array(V.length * 3);
    for (let i = 0; i < V.length; i++) {
      const v = pos(V[i][0], V[i][1], z[i]); p[i * 3] = v.x; p[i * 3 + 1] = v.y; p[i * 3 + 2] = v.z;
      const c = tint || depthColor(z[i]); col[i * 3] = c.r; col[i * 3 + 1] = c.g; col[i * 3 + 2] = c.b;
    }
    geom.setAttribute('position', new THREE.BufferAttribute(p, 3));
    geom.setAttribute('color', new THREE.BufferAttribute(col, 3));
    geom.computeVertexNormals(); geom.computeBoundingSphere();
  };
  rebuild();
  const [group, sub] = split(s.name);
  const e = { group, sub, obj: mesh, on: surfEntries.length === 0, stage: null, rebuild, surf: s }; // first surface on
  surfEntries.push(e); return e;
}

function toVecs(pts) { return pts.map((p) => pos(p[0], p[1], p[2])); }
function buildPrim(kind, pr, color) {
  const v = toVecs(pr.pts);
  if (kind === 'points') return new THREE.Points(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.PointsMaterial({ color, size: (pr.size || 3) * span * 0.0012, map: discTex,
      transparent: true, alphaTest: 0.5, depthWrite: false }));
  // depthTest:false -> lines (contours/edges) visible on top of solid surface, not hidden beneath it
  if (kind === 'line') return new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color, depthTest: false, transparent: true }));
  if (kind === 'polyline') return new THREE.Line(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color, depthTest: false, transparent: true }));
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
function buildLayerObj(ly) {
  const g = new THREE.Group();
  for (const pr of ly.prims) g.add(buildPrim(ly.kind, pr, new THREE.Color(pr.color || '#fff')));
  return g;
}
function defaultOn(ly) {
  return ly.name.startsWith('upscale/') || ly.name === 'map/contours' || ly.name === 'map/walls' ||
    ly.name === 'map/quay' || ly.name === 'map/soundings-pits' || ly.name === 'map/soundings-banks' ||
    ly.name.startsWith('classification/');
}
function makeLayerEntry(ly) {
  let obj = buildLayerObj(ly); scene.add(obj);
  const [group, sub] = split(ly.name);
  const e = { group, sub, obj, on: defaultOn(ly), stage: ly.stage,
    color: (ly.prims[0] && ly.prims[0].color) || '#fff' };
  e.rebuild = () => { scene.remove(e.obj); e.obj = buildLayerObj(ly); scene.add(e.obj); };
  return e;
}

// section — also an entity. #145: draw the Section L contour on EVERY visible surface, each in that
// surface's own colour (tinted sheets keep their tint; depth-coloured sheets take the depth colour at
// the current level), so before/after and DEM/TIN can be compared in one slice.
const sectionGroup = new THREE.Group(); scene.add(sectionGroup);
let secInfo = null; // panel status line, assigned when the section group is built
function sectionColor(e) {
  return e.surf.color ? new THREE.Color(e.surf.color) : depthColor(curLevel);
}
function updateSection() {
  for (const o of sectionGroup.children) { o.geometry.dispose(); o.material.dispose(); }
  sectionGroup.clear();
  for (const e of surfEntries) {
    if (!e.obj.visible) continue;
    const s = e.surf, V = s.vertices, tris = s.triangles, z = s.z, pts = [];
    for (const [p0, p1, p2] of tris) {
      const idx = [p0, p1, p2], cross = [];
      for (let k = 0; k < 3; k++) {
        const i0 = idx[k], i1 = idx[(k + 1) % 3];
        if ((z[i0] < curLevel) === (z[i1] < curLevel)) continue;
        const lo = Math.min(i0, i1), hi = Math.max(i0, i1), t = (curLevel - z[lo]) / (z[hi] - z[lo]);
        cross.push([V[lo][0] + t * (V[hi][0] - V[lo][0]), V[lo][1] + t * (V[hi][1] - V[lo][1])]);
      }
      if (cross.length === 2) pts.push(pos(cross[0][0], cross[0][1], curLevel), pos(cross[1][0], cross[1][1], curLevel));
    }
    if (!pts.length) continue;
    const line = new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(pts),
      new THREE.LineBasicMaterial({ color: sectionColor(e), depthTest: false, transparent: true, opacity: 0.95 }));
    line.name = 'section:' + e.group + '/' + e.sub;
    sectionGroup.add(line);
  }
  if (secInfo) secInfo.textContent = sectionGroup.children.length + ' visible surface(s) sliced at this L';
}
const sectionEntry = { group: 'section', sub: 'section', obj: sectionGroup, on: true, stage: null,
  color: '#ff3b6b', rebuild: updateSection };

// Regular grid (DEM): triangulate in JS (passed compactly as z[], mesh built by viewer) and run
// through the same path as surface — wireframe/section/pick work the same way.
function gridToSurf(g) {
  const vertices = [], z = [], triangles = [];
  for (let j = 0; j < g.ny; j++) for (let i = 0; i < g.nx; i++) {
    vertices.push([g.x0 + i * g.dx, g.y0 + j * g.dy]); z.push(g.z[j * g.nx + i]);
  }
  for (let j = 0; j + 1 < g.ny; j++) for (let i = 0; i + 1 < g.nx; i++) {
    const a = j * g.nx + i;
    triangles.push([a, a + 1, a + g.nx], [a + 1, a + 1 + g.nx, a + g.nx]);
  }
  return { name: g.name, vertices, triangles, z };
}
for (const g of (P.grids || [])) entries.push(makeSurfaceEntry(gridToSurf(g))); // DEM first -> on by default
for (const s of (P.surfaces || [])) entries.push(makeSurfaceEntry(s));
entries.push(sectionEntry);
for (const ly of (P.layers || [])) entries.push(makeLayerEntry(ly));

function applyVis() { for (const e of entries) e.obj.visible = e.on; } // no stage filter — layers controlled directly
function rebuildAll() { for (const e of entries) e.rebuild(); updateSection(); applyVis(); }

// --- camera fly / pick --------------------------------------------------------------------------
function tween(t1, c1) {
  const t0 = controls.target.clone(), c0 = camera.position.clone(), start = performance.now();
  (function step(now) {
    const k = Math.min(1, (now - start) / 600), e = k < 0.5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2;
    controls.target.lerpVectors(t0, t1, e); camera.position.lerpVectors(c0, c1, e); controls.update();
    if (k < 1) requestAnimationFrame(step);
  })(performance.now());
}
const ray = new THREE.Raycaster();
function pickPoint(ev) {
  const m = new THREE.Vector2((ev.clientX / innerWidth) * 2 - 1, -(ev.clientY / innerHeight) * 2 + 1);
  ray.setFromCamera(m, camera);
  const meshes = surfEntries.filter((e) => e.obj.visible).map((e) => e.obj);
  const hit = ray.intersectObjects(meshes, false)[0]; return hit ? hit.point : null;
}
renderer.domElement.addEventListener('dblclick', (ev) => {
  const p = pickPoint(ev); if (!p) return;
  const dir = camera.position.clone().sub(controls.target).normalize();
  tween(p, p.clone().add(dir.multiplyScalar(camera.position.distanceTo(controls.target))));
});

// --- unified panel: global + flat layer tree + stages + landmarks + feedback ---------------
const panel = document.getElementById('panel');
function grp(title) {
  const d = document.createElement('div'); d.className = 'grp';
  const h = document.createElement('strong'); h.textContent = title; d.appendChild(h); panel.appendChild(d); return d;
}
function check(label, on, cb, color) {
  const l = document.createElement('label'), c = document.createElement('input');
  c.type = 'checkbox'; c.checked = on; c.addEventListener('change', () => cb(c.checked));
  l.appendChild(c);
  if (color) { const sw = document.createElement('span'); sw.className = 'sw'; sw.style.background = color; l.appendChild(sw); }
  l.appendChild(document.createTextNode(' ' + label)); return l;
}

// global: vertical + section L
const vg = grp('Vertical ×8'); const vex = document.createElement('input');
vex.type = 'range'; vex.min = '1'; vex.max = '30'; vex.value = '8'; vg.appendChild(vex);
vex.addEventListener('input', () => { vexag = +vex.value; vg.querySelector('strong').textContent = 'Vertical ×' + vexag; rebuildAll(); });
const sg = grp('Section L = — m'); const lvl = document.createElement('input');
lvl.type = 'range'; lvl.min = (zmin + 0.05).toFixed(2); lvl.max = (zmax - 0.05).toFixed(2); lvl.step = '0.05';
lvl.value = refD.toFixed(2); sg.appendChild(lvl);
lvl.addEventListener('input', () => { curLevel = +lvl.value; sg.querySelector('strong').textContent = 'Section L = ' + curLevel.toFixed(2) + ' m'; updateSection(); });
secInfo = document.createElement('div'); secInfo.style.cssText = 'font-size:11px;color:#9fb0c0;margin-top:4px';
sg.appendChild(secInfo);

// #145 side view: the horizontal Section L slice is seen edge-on from a low camera, so all visible
// surfaces' vertical relief (and their section colours) line up left-to-right in one profile.
const viewg = grp('View');
const viewRow = document.createElement('div'); viewRow.style.cssText = 'display:flex;gap:6px;margin-top:4px';
function viewButton(label, cb) {
  const b = document.createElement('button'); b.className = 'btn'; b.textContent = label;
  b.addEventListener('click', cb); return b;
}
viewRow.append(
  viewButton('Side view', () => {
    const target = pos(cx, cy, refD);
    tween(target, new THREE.Vector3(target.x, target.y + span * 0.06, target.z - span * 1.4));
  }),
  viewButton('Top view', () => {
    const target = pos(cx, cy, refD);
    tween(target, new THREE.Vector3(target.x, target.y + span * 1.5, target.z + 1));
  }));
viewg.appendChild(viewRow);
// surface view: solid/wireframe — global for ALL surfaces, regardless of layers
const wg = grp('Surface view');
wg.appendChild(check('wireframe', false, (on) => { for (const e of surfEntries) e.obj.material.wireframe = on; }));

// flat tree: all code entities by group
const tree = grp('Layers (everything code drew)');
const byGroup = {};
for (const e of entries) (byGroup[e.group] ||= []).push(e);
for (const gname of Object.keys(byGroup)) {
  const h = document.createElement('div'); h.style.cssText = 'margin:6px 0 2px;color:#9fb0c0;font-weight:600';
  h.textContent = gname; tree.appendChild(h);
  for (const e of byGroup[gname]) tree.appendChild(check(e.sub, e.on,
    (on) => { e.on = on; applyVis(); updateSection(); }, e.color));
}

if ((P.landmarks || []).length) {
  const b = grp('Fly here'), sel = document.createElement('select'); sel.style.width = '100%';
  sel.innerHTML = '<option value="-1">— landmark —</option>';
  P.landmarks.forEach((l, i) => { sel.innerHTML += `<option value="${i}">${l.name}</option>`; });
  sel.addEventListener('change', () => {
    const i = +sel.value; if (i < 0) return;
    const l = P.landmarks[i], target = pos(l.at[0], l.at[1], l.at[2]);
    const dir = camera.position.clone().sub(controls.target).normalize();
    tween(target, target.clone().add(dir.multiplyScalar(Math.max(l.radius * 2.5, span * 0.05))));
  });
  b.appendChild(sel);
}
const fb = grp('Feedback');
const fbSt = document.createElement('div'); fbSt.textContent = 'Shift+click on surface — add note'; fb.appendChild(fbSt);
renderer.domElement.addEventListener('click', (ev) => {
  if (!ev.shiftKey) return;
  const p = pickPoint(ev); if (!p) return;
  const world = [p.x + cx, cy - p.z, refD - p.y / vexag];
  const note = prompt('Note for point (world ' + world.map((n) => n.toFixed(1)).join(', ') + '):');
  if (note === null) return;
  const rec = { x: world[0], y: world[1], depth: world[2], note };
  fetch('/feedback', { method: 'POST', body: JSON.stringify(rec) })
    .then((r) => { fbSt.textContent = r.ok ? 'feedback -> feedback.json' : 'no endpoint — in clipboard'; })
    .catch(() => { navigator.clipboard?.writeText(JSON.stringify(rec)); fbSt.textContent = 'no server — JSON in clipboard'; });
});

// --- init ---------------------------------------------------------------------------------------
sg.querySelector('strong').textContent = 'Section L = ' + curLevel.toFixed(2) + ' m';
updateSection(); applyVis();
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix(); renderer.setSize(innerWidth, innerHeight);
});
(function animate() { requestAnimationFrame(animate); controls.update(); renderer.render(scene, camera); })();
