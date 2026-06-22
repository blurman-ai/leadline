// leadline steps-demo — plotting only. Reads window.STEPS_DATA: base TIN + per-pass inserted points.
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

const D = window.STEPS_DATA;
if (!D) { throw new Error('steps_data.js missing'); }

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

const root = new THREE.Group();
root.scale.y = 8;
scene.add(root);
function pos(x, y, d) { return new THREE.Vector3(x - cx, refD - d, -(y - cy)); }

const layers = {};
function addLayer(id, obj) { layers[id] = obj; root.add(obj); }

// base TIN edges
{
  const N = D.base.nodes, pts = [];
  for (const e of D.base.edges) {
    const a = N[e[0]], b = N[e[1]];
    pts.push(pos(a[0], a[1], a[2]), pos(b[0], b[1], b[2]));
  }
  addLayer('base', new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(pts),
    new THREE.LineBasicMaterial({ color: 0x44505c })));
}

// per-pass: inserted points (rainbow, bright) + resulting TIN after the pass (dim, same hue)
const COLORS = [0x49d07a, 0xffd400, 0xff9a3d, 0xff3b3b, 0xc451ff, 0x3da5ff];
function tinSegs(tin) {
  const N = tin.nodes, pts = [];
  for (const e of tin.edges) {
    const a = N[e[0]], b = N[e[1]];
    pts.push(pos(a[0], a[1], a[2]), pos(b[0], b[1], b[2]));
  }
  return pts;
}
(D.passes || []).forEach((pass, i) => {
  const col = COLORS[i % COLORS.length];
  const pts = [];
  for (const p of (pass.pts || [])) { pts.push(pos(p[0], p[1], p[2])); }
  addLayer('p' + i, new THREE.Points(new THREE.BufferGeometry().setFromPoints(pts),
    new THREE.PointsMaterial({ color: col, size: 5.5, sizeAttenuation: false })));
  if (pass.tin) {
    const tinLayer = new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(tinSegs(pass.tin)),
      new THREE.LineBasicMaterial({ color: col, transparent: true, opacity: 0.35 }));
    tinLayer.visible = false;
    addLayer('t' + i, tinLayer);
  }
});

function bind(id, layer, def) {
  const el = document.getElementById(id);
  if (!el || !layers[layer]) { return; }
  layers[layer].visible = def;
  el.checked = def;
  el.onchange = () => { layers[layer].visible = el.checked; };
}
bind('ly-base', 'base', true);
for (let i = 0; i < 6; i++) {
  bind('ly-p' + i, 'p' + i, true);
  bind('ly-t' + i, 't' + i, false);
}

const vx = document.getElementById('vexag');
vx.oninput = () => { root.scale.y = +vx.value; document.getElementById('vex').textContent = vx.value; };

addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});
(function loop() { requestAnimationFrame(loop); controls.update(); renderer.render(scene, camera); })();
