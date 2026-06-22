// leadline insert-demo — plotting only. Reads window.INSERT_DATA and draws exactly three layers:
// TIN before insertion (gray), inserted points (red), TIN after (green). No geometry math here.
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

const D = window.INSERT_DATA;
if (!D) { throw new Error('insert_data.js missing'); }

const [xmin, xmax, ymin, ymax, zmin, zmax] = D.bbox;
const cx = (xmin + xmax) / 2, cy = (ymin + ymax) / 2, refD = (zmin + zmax) / 2;
const span = Math.max(xmax - xmin, ymax - ymin) || 1;

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x11151c);
const camera = new THREE.PerspectiveCamera(50, innerWidth / innerHeight, 0.1, span * 50);
camera.position.set(span * 0.7, span * 0.6, span * 0.7);
const renderer = new THREE.WebGLRenderer({ canvas: document.getElementById('c'), antialias: true });
renderer.setPixelRatio(devicePixelRatio);
renderer.setSize(innerWidth, innerHeight);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
scene.add(new THREE.AmbientLight(0xffffff, 0.9));

// world (x,y,depth) -> scene (Y up; shallower = higher). Vertical exaggeration via the root group scale.
const root = new THREE.Group();
root.scale.y = 8;
scene.add(root);
function pos(x, y, d) { return new THREE.Vector3(x - cx, refD - d, -(y - cy)); }

const layers = {};
function addLayer(id, obj) { layers[id] = obj; root.add(obj); }

function edgesLayer(id, tin, color) {
  const N = tin.nodes, pts = [];
  for (const e of tin.edges) {
    const a = N[e[0]], b = N[e[1]];
    pts.push(pos(a[0], a[1], a[2]), pos(b[0], b[1], b[2]));
  }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  addLayer(id, new THREE.LineSegments(g, new THREE.LineBasicMaterial({ color })));
}
edgesLayer('before', D.before, 0x7f8a99);
edgesLayer('after', D.after, 0x49d07a);

{
  const pts = [];
  for (const p of D.inserted) { pts.push(pos(p[0], p[1], p[2])); }
  const g = new THREE.BufferGeometry().setFromPoints(pts);
  // маленькие точки в ПИКСЕЛЯХ (sizeAttenuation:false) — не раздуваются при зуме
  addLayer('inserted', new THREE.Points(g, new THREE.PointsMaterial({ color: 0xff3b3b, size: 3.5, sizeAttenuation: false })));
}

// оставшиеся щепки по kind: 1 = с ПЕРЕПАДОМ (мишень, жёлтым), 0 = ПЛОСКАЯ (invalid-flat, серым).
// Заливка ловит широкие грани, рёбра — тонкие иглы.
function remainingLayer(id, kind, color) {
  const N = D.after.nodes, fill = [], lines = [];
  for (const t of (D.remaining || [])) {
    if (t[3] !== kind) continue;
    const a = pos(N[t[0]][0], N[t[0]][1], N[t[0]][2]);
    const b = pos(N[t[1]][0], N[t[1]][1], N[t[1]][2]);
    const c = pos(N[t[2]][0], N[t[2]][1], N[t[2]][2]);
    fill.push(a, b, c);
    lines.push(a, b, b, c, c, a);
  }
  const grp = new THREE.Group();
  grp.add(new THREE.Mesh(new THREE.BufferGeometry().setFromPoints(fill),
    new THREE.MeshBasicMaterial({ color, side: THREE.DoubleSide, transparent: true, opacity: 0.55 })));
  grp.add(new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(lines),
    new THREE.LineBasicMaterial({ color })));
  addLayer(id, grp);
}
remainingLayer('span', 1, 0xffd400); // с перепадом — реальная мишень
remainingLayer('flat', 0, 0x6b7785); // плоские (invalid-flat) — отдельный вопрос

function bind(id, layer, def) {
  const el = document.getElementById(id);
  layers[layer].visible = def;
  el.checked = def;
  el.onchange = () => { layers[layer].visible = el.checked; };
}
bind('ly-before', 'before', true);
bind('ly-inserted', 'inserted', true);
bind('ly-after', 'after', false);
bind('ly-span', 'span', true);
bind('ly-flat', 'flat', false);

const vx = document.getElementById('vexag');
vx.oninput = () => { root.scale.y = +vx.value; document.getElementById('vex').textContent = vx.value; };

addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});
(function loop() { requestAnimationFrame(loop); controls.update(); renderer.render(scene, camera); })();
