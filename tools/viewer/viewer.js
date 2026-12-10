// leadline viewer (052+085+160) — PURE VISUALIZATION, ONE generic renderer. Reads window.LEADLINE_PROBE
// or live JSON from POST /recompute and renders surfaces + layers + section slice. Mesh geometry/depths
// are not reconstructed; dynamic depth-slice intersections are computed here in JS by scanning triangles.
import * as THREE from 'three';
import { OrbitControls } from './vendor/OrbitControls.js';

let PRESETS = [];

const scene = new THREE.Scene();
scene.background = new THREE.Color(0x11151c);
const camera = new THREE.PerspectiveCamera(50, innerWidth / innerHeight, 0.1, 1e6);
const renderer = new THREE.WebGLRenderer({ canvas: document.getElementById('c'), antialias: true });
renderer.setPixelRatio(devicePixelRatio);
renderer.setSize(innerWidth, innerHeight);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.zoomToCursor = true;
scene.add(new THREE.AmbientLight(0xffffff, 0.7));
const sun = new THREE.DirectionalLight(0xffffff, 0.8);
sun.position.set(1, 2, 1.5);
scene.add(sun);

const discTex = (() => {
  const c = document.createElement('canvas');
  c.width = c.height = 64;
  const x = c.getContext('2d');
  x.beginPath();
  x.arc(32, 32, 30, 0, 2 * Math.PI);
  x.fillStyle = '#fff';
  x.fill();
  return new THREE.CanvasTexture(c);
})();

const split = (name) => {
  const i = name.indexOf('/');
  return i > 0 ? [name.slice(0, i), name.slice(i + 1)] : [name, name];
};

// --- dynamic scene state ------------------------------------------------------------------------
let P = null;
let xmin = 0, ymin = 0, xmax = 1, ymax = 1, zmin = 0, zmax = 1;
let cx = 0, cy = 0, refD = 0, span = 1;
let vexag = 8, curLevel = 0, wireframeOn = false;
const entries = [];
const surfEntries = [];
const visOverrides = {}; // preserve checkbox state across live recomputes
const sectionGroup = new THREE.Group();
scene.add(sectionGroup);
let secInfo = null, sgStrong = null, lvlInput = null;

function pos(x, y, depth) { return new THREE.Vector3(x - cx, (refD - depth) * vexag, -(y - cy)); }
function depthColor(d) {
  const t = zmax > zmin ? (d - zmin) / (zmax - zmin) : 0.5;
  return new THREE.Color().setHSL(0.58 - 0.45 * (1 - t), 0.55, 0.35 + 0.25 * (1 - t));
}

function disposeObj(obj) {
  obj.traverse((o) => {
    if (o.geometry) o.geometry.dispose();
    if (o.material) {
      if (Array.isArray(o.material)) o.material.forEach((m) => m.dispose());
      else o.material.dispose();
    }
  });
}

let confidenceEncodingOn = true;

function confidenceFragmentPatch() {
  return `
  float conf = clamp(vConfidence, 0.0, 1.0);
  if (uConfidenceEnabled > 0.5) {
    diffuseColor.a *= mix(0.32, 1.0, conf);
    float phase = fract((gl_FragCoord.x + gl_FragCoord.y) / 7.0);
    float stripe = 1.0 - smoothstep(0.45, 0.95, min(phase, 1.0 - phase) * 7.0);
    float uncertainty = 1.0 - smoothstep(0.47, 0.63, conf);
    outgoingLight = mix(outgoingLight, uHatchColor, stripe * uncertainty * 0.34);
  }
  #include <opaque_fragment>`;
}

function makeSurfaceMaterial(tint) {
  const mat = tint
    ? new THREE.MeshStandardMaterial({ color: tint, side: THREE.DoubleSide, roughness: 0.9,
        transparent: true, opacity: 0.6, wireframe: wireframeOn })
    : new THREE.MeshStandardMaterial({ vertexColors: true, side: THREE.DoubleSide, roughness: 0.9,
        transparent: true, wireframe: wireframeOn });
  mat.userData.uConfidenceEnabled = { value: confidenceEncodingOn ? 1 : 0 };
  mat.userData.uHatchColor = { value: new THREE.Color(0x182832) };
  mat.onBeforeCompile = (shader) => {
    shader.uniforms.uConfidenceEnabled = mat.userData.uConfidenceEnabled;
    shader.uniforms.uHatchColor = mat.userData.uHatchColor;
    shader.vertexShader = ('attribute float confidence;\nvarying float vConfidence;\n' + shader.vertexShader)
      .replace('#include <begin_vertex>', '#include <begin_vertex>\n  vConfidence = confidence;');
    shader.fragmentShader = ('varying float vConfidence;\nuniform float uConfidenceEnabled;\nuniform vec3 uHatchColor;\n' +
      shader.fragmentShader).replace('#include <opaque_fragment>', confidenceFragmentPatch());
  };
  return mat;
}

function makeSurfaceEntry(s) {
  const geom = new THREE.BufferGeometry();
  const tint = s.color ? new THREE.Color(s.color) : null;
  const mat = makeSurfaceMaterial(tint);
  const mesh = new THREE.Mesh(geom, mat);
  scene.add(mesh);
  const rebuild = () => {
    geom.setIndex(s.triangles.flat());
    const V = s.vertices, z = s.z, p = new Float32Array(V.length * 3), col = new Float32Array(V.length * 3);
    const confidence = new Float32Array(V.length);
    const exportedConfidence = s._CONFIDENCE || s.confidence || [];
    for (let i = 0; i < V.length; i++) {
      const v = pos(V[i][0], V[i][1], z[i]);
      p[i * 3] = v.x; p[i * 3 + 1] = v.y; p[i * 3 + 2] = v.z;
      const c = tint || depthColor(z[i]);
      col[i * 3] = c.r; col[i * 3 + 1] = c.g; col[i * 3 + 2] = c.b;
      confidence[i] = Number.isFinite(exportedConfidence[i]) ? exportedConfidence[i] : 1;
    }
    geom.setAttribute('position', new THREE.BufferAttribute(p, 3));
    geom.setAttribute('color', new THREE.BufferAttribute(col, 3));
    geom.setAttribute('confidence', new THREE.BufferAttribute(confidence, 1));
    geom.computeVertexNormals();
    geom.computeBoundingSphere();
  };
  rebuild();
  const [group, sub] = split(s.name);
  const defOn = surfEntries.length === 0;
  const on = s.name in visOverrides ? visOverrides[s.name] : defOn;
  const e = { fullName: s.name, group, sub, obj: mesh, on, stage: null, rebuild, surf: s, color: s.color };
  surfEntries.push(e);
  return e;
}

function toVecs(pts) { return pts.map((p) => pos(p[0], p[1], p[2])); }
function buildPrim(kind, pr, color) {
  const v = toVecs(pr.pts);
  if (kind === 'points') return new THREE.Points(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.PointsMaterial({ color, size: (pr.size || 3) * span * 0.0012, map: discTex,
      transparent: true, alphaTest: 0.5, depthWrite: false }));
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
  return ly.name.startsWith('upscale/') || ly.name.startsWith('truth/') || ly.name.startsWith('naive/') ||
    ly.name.startsWith('synthetic/') || ly.name.startsWith('analysis/') || ly.name === 'map/contours' || ly.name === 'map/walls' ||
    ly.name === 'map/quay' || ly.name === 'map/soundings-pits' || ly.name === 'map/soundings-banks' ||
    ly.name.startsWith('classification/');
}

function makeLayerEntry(ly) {
  let obj = buildLayerObj(ly);
  scene.add(obj);
  const [group, sub] = split(ly.name);
  const on = ly.name in visOverrides ? visOverrides[ly.name] : defaultOn(ly);
  const e = { fullName: ly.name, group, sub, obj, on, stage: ly.stage,
    color: (ly.prims[0] && ly.prims[0].color) || '#fff' };
  e.rebuild = () => {
    scene.remove(e.obj);
    disposeObj(e.obj);
    e.obj = buildLayerObj(ly);
    scene.add(e.obj);
  };
  return e;
}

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

const sectionEntry = { fullName: 'section/section', group: 'section', sub: 'section', obj: sectionGroup,
  on: true, stage: null, color: '#ff3b6b', rebuild: updateSection };

function gridToSurf(g) {
  const vertices = [], z = [], triangles = [];
  for (let j = 0; j < g.ny; j++) for (let i = 0; i < g.nx; i++) {
    vertices.push([g.x0 + i * g.dx, g.y0 + j * g.dy]);
    z.push(g.z[j * g.nx + i]);
  }
  for (let j = 0; j + 1 < g.ny; j++) for (let i = 0; i + 1 < g.nx; i++) {
    const a = j * g.nx + i;
    triangles.push([a, a + 1, a + g.nx], [a + 1, a + 1 + g.nx, a + g.nx]);
  }
  return { name: g.name, vertices, triangles, z };
}

function applyVis() { for (const e of entries) e.obj.visible = e.on; }
function rebuildAll() { for (const e of entries) e.rebuild(); applyVis(); updateSection(); }

function setLayerVisible(fullName, on) {
  visOverrides[fullName] = on;
  for (const e of entries) {
    if (e.fullName === fullName) e.on = on;
  }
  applyVis();
  updateSection();
}

// --- camera fly / pick --------------------------------------------------------------------------
function tween(t1, c1) {
  const t0 = controls.target.clone(), c0 = camera.position.clone(), start = performance.now();
  (function step(now) {
    const k = Math.min(1, (now - start) / 600);
    const e = k < 0.5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2;
    controls.target.lerpVectors(t0, t1, e);
    camera.position.lerpVectors(c0, c1, e);
    controls.update();
    if (k < 1) requestAnimationFrame(step);
  })(performance.now());
}

const ray = new THREE.Raycaster();
function pickPoint(ev) {
  const m = new THREE.Vector2((ev.clientX / innerWidth) * 2 - 1, -(ev.clientY / innerHeight) * 2 + 1);
  ray.setFromCamera(m, camera);
  const meshes = surfEntries.filter((e) => e.obj.visible).map((e) => e.obj);
  const hit = ray.intersectObjects(meshes, false)[0];
  return hit ? hit.point : null;
}

renderer.domElement.addEventListener('dblclick', (ev) => {
  const p = pickPoint(ev);
  if (!p) return;
  const dir = camera.position.clone().sub(controls.target).normalize();
  tween(p, p.clone().add(dir.multiplyScalar(camera.position.distanceTo(controls.target))));
});

// --- left panel ---------------------------------------------------------------------------------
const panel = document.getElementById('panel');
function grp(parent, title) {
  const d = document.createElement('div');
  d.className = 'grp';
  const h = document.createElement('strong');
  h.textContent = title;
  d.appendChild(h);
  parent.appendChild(d);
  return d;
}

function check(label, on, cb, color) {
  const l = document.createElement('label'), c = document.createElement('input');
  c.type = 'checkbox';
  c.checked = on;
  c.addEventListener('change', () => cb(c.checked));
  l.appendChild(c);
  if (color) {
    const sw = document.createElement('span');
    sw.className = 'sw';
    sw.style.background = color;
    l.appendChild(sw);
  }
  l.appendChild(document.createTextNode(' ' + label));
  return { label: l, input: c };
}

function rebuildLeftPanel() {
  panel.innerHTML = '<h1>leadline viewer</h1>';
  const vg = grp(panel, 'Vertical ×' + vexag);
  const vex = document.createElement('input');
  vex.type = 'range'; vex.min = '1'; vex.max = '30'; vex.value = String(vexag);
  vg.appendChild(vex);
  vex.addEventListener('input', () => {
    vexag = +vex.value;
    vg.querySelector('strong').textContent = 'Vertical ×' + vexag;
    rebuildAll();
  });

  const sg = grp(panel, 'Section L = ' + curLevel.toFixed(2) + ' m');
  sgStrong = sg.querySelector('strong');
  lvlInput = document.createElement('input');
  lvlInput.type = 'range';
  lvlInput.min = (zmin + 0.05).toFixed(2);
  lvlInput.max = (zmax - 0.05).toFixed(2);
  lvlInput.step = '0.05';
  lvlInput.value = curLevel.toFixed(2);
  sg.appendChild(lvlInput);
  lvlInput.addEventListener('input', () => {
    curLevel = +lvlInput.value;
    sgStrong.textContent = 'Section L = ' + curLevel.toFixed(2) + ' m';
    updateSection();
  });
  secInfo = document.createElement('div');
  secInfo.className = 'muted';
  secInfo.style.marginTop = '4px';
  sg.appendChild(secInfo);

  const viewg = grp(panel, 'View');
  const viewRow = document.createElement('div');
  viewRow.style.cssText = 'display:flex;gap:6px;margin-top:4px';
  const viewButton = (label, cb) => {
    const b = document.createElement('button');
    b.className = 'btn';
    b.textContent = label;
    b.addEventListener('click', cb);
    return b;
  };
  viewRow.append(
    viewButton('Side view', () => {
      const target = pos(cx, cy, refD);
      tween(target, new THREE.Vector3(target.x, target.y + span * 0.06, target.z - span * 1.4));
    }),
    viewButton('Top view', () => {
      const target = pos(cx, cy, refD);
      tween(target, new THREE.Vector3(target.x, target.y + span * 1.5, target.z + 1));
    }),
  );
  viewg.appendChild(viewRow);

  const wg = grp(panel, 'Surface view');
  wg.appendChild(check('wireframe', wireframeOn, (on) => {
    wireframeOn = on;
    for (const e of surfEntries) e.obj.material.wireframe = on;
  }).label);
  wg.appendChild(check('confidence opacity + hatching', confidenceEncodingOn, (on) => {
    confidenceEncodingOn = on;
    for (const e of surfEntries) e.obj.material.userData.uConfidenceEnabled.value = on ? 1 : 0;
  }).label);

  const tree = grp(panel, 'Layers (everything code drew)');
  const byGroup = {};
  for (const e of entries) (byGroup[e.group] ||= []).push(e);
  for (const gname of Object.keys(byGroup)) {
    const h = document.createElement('div');
    h.style.cssText = 'margin:6px 0 2px;color:#9fb0c0;font-weight:600';
    h.textContent = gname;
    tree.appendChild(h);
    for (const e of byGroup[gname]) {
      tree.appendChild(check(e.sub, e.on, (on) => setLayerVisible(e.fullName, on), e.color).label);
    }
  }

  if ((P.landmarks || []).length) {
    const b = grp(panel, 'Fly here'), sel = document.createElement('select');
    sel.innerHTML = '<option value="-1">— landmark —</option>';
    P.landmarks.forEach((l, i) => { sel.innerHTML += `<option value="${i}">${l.name}</option>`; });
    sel.addEventListener('change', () => {
      const i = +sel.value;
      if (i < 0) return;
      const l = P.landmarks[i], target = pos(l.at[0], l.at[1], l.at[2]);
      const dir = camera.position.clone().sub(controls.target).normalize();
      tween(target, target.clone().add(dir.multiplyScalar(Math.max(l.radius * 2.5, span * 0.05))));
    });
    b.appendChild(sel);
  }

  const fb = grp(panel, 'Feedback');
  const fbSt = document.createElement('div');
  fbSt.textContent = 'Shift+click on surface — add note';
  fb.appendChild(fbSt);
  fb._statusEl = fbSt;
}

renderer.domElement.addEventListener('click', (ev) => {
  if (!ev.shiftKey) return;
  const p = pickPoint(ev);
  if (!p) return;
  const world = [p.x + cx, cy - p.z, refD - p.y / vexag];
  const note = prompt('Note for point (world ' + world.map((n) => n.toFixed(1)).join(', ') + '):');
  if (note === null) return;
  const rec = { x: world[0], y: world[1], depth: world[2], note };
  fetch('/feedback', { method: 'POST', body: JSON.stringify(rec) })
    .then((r) => {
      const st = panel.querySelector('.grp:last-child div');
      if (st) st.textContent = r.ok ? 'feedback -> feedback.json' : 'no endpoint — in clipboard';
    })
    .catch(() => { navigator.clipboard?.writeText(JSON.stringify(rec)); });
});

function loadScene(newScene, resetCamera) {
  P = newScene;
  for (const e of entries) {
    if (e !== sectionEntry) {
      scene.remove(e.obj);
      disposeObj(e.obj);
    }
  }
  entries.length = 0;
  surfEntries.length = 0;

  [xmin, ymin, xmax, ymax, zmin, zmax] = P.bbox;
  cx = (xmin + xmax) / 2;
  cy = (ymin + ymax) / 2;
  refD = (zmin + zmax) / 2;
  span = Math.max(xmax - xmin, ymax - ymin) || 1;
  camera.far = span * 50;
  camera.updateProjectionMatrix();

  if (resetCamera) {
    curLevel = refD;
    controls.target.set(0, 0, 0);
    camera.position.set(span * 0.6, span * 0.7, span * 0.6);
    controls.update();
  }

  for (const g of (P.grids || [])) entries.push(makeSurfaceEntry(gridToSurf(g)));
  for (const s of (P.surfaces || [])) entries.push(makeSurfaceEntry(s));
  entries.push(sectionEntry);
  for (const ly of (P.layers || [])) entries.push(makeLayerEntry(ly));

  rebuildLeftPanel();
  applyVis();
  updateSection();
}

// --- right panel: Geomorph Knobs (#159/#160/#162) ----------------------------------------------
// The control set, defaults, ranges, and citations come from the C++ schema served at /schema;
// scene availability comes from the manifest served at /presets.json (#165).
const knobsRoot = document.getElementById('knobs');
const knobState = { preset: null, params: {}, schema: null };
const uiRefs = {};
let inflight = false, pendingRecompute = false, debounceTimer = null, lastPreset = null;

async function fetchPresets() {
  try {
    const resp = await fetch('/presets.json');
    if (!resp.ok) throw new Error('presets HTTP ' + resp.status);
    const data = await resp.json();
    const rows = Array.isArray(data) ? data : data.presets;
    return (rows || []).filter((p) => p && p.id && p.label);
  } catch (err) {
    return [];
  }
}

async function fetchSchema() {
  const resp = await fetch('/schema');
  if (!resp.ok) throw new Error('schema unavailable: HTTP ' + resp.status);
  return await resp.json();
}

function schemaParams(schema) {
  const out = {};
  for (const spec of schema.groups.tension) out[spec.key] = spec.default;
  return out;
}

function schemaUiSpecs(schema) {
  return schema.groups.tension.filter((spec) => spec.ui);
}

function firstAvailablePreset() {
  return PRESETS.find((p) => p.available !== false) || null;
}

function setBadge(metrics, statusText) {
  const b = uiRefs.badge;
  if (!b) return;
  if (statusText) {
    b.innerHTML = `<span class="muted">${statusText}</span>`;
    return;
  }
  if (!metrics) {
    b.innerHTML = '<span class="muted">Adjust a knob or select a preset to run live C++ recompute.</span>';
    return;
  }
  const hasH = metrics.hasHoldout;
  const refStr = hasH ? metrics.ref_mean_m.toFixed(1) + ' m' : '—';
  const recStr = hasH ? metrics.recon_mean_m.toFixed(1) + ' m' : '—';
  const p95Str = hasH ? metrics.p95_m.toFixed(1) + ' m' : '—';
  b.innerHTML =
    `<div class="row"><span>ref_mean: <b>${refStr}</b></span><span>recon_mean: <b>${recStr}</b></span></div>` +
    `<div class="row"><span>p95: <b>${p95Str}</b></span><span>p_used: <b>${metrics.usedDepthPower.toFixed(2)}</b></span></div>` +
    `<div class="row"><span>nodes: <b>${metrics.originalNodes}+${metrics.freeNodes}</b></span><span>wall: <b>${metrics.wall_ms.toFixed(0)} ms</b></span></div>`;
}

async function runRecompute() {
  if (!knobState.schema) {
    setBadge(null, 'schema unavailable; live knobs require the gateway');
    return;
  }
  if (!knobState.preset) {
    setBadge(null, 'no available scene preset');
    return;
  }
  if (inflight) { pendingRecompute = true; return; }
  inflight = true;
  const resetCam = lastPreset !== knobState.preset;
  lastPreset = knobState.preset;
  try {
    const resp = await fetch('/recompute', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ preset: knobState.preset, params: knobState.params }),
    });
    const data = await resp.json();
    if (!resp.ok || data.error) {
      const message = typeof data.error === 'object' && data.error !== null ? data.error.message : data.error;
      setBadge(null, 'error: ' + (message || resp.status));
    } else {
      loadScene(data.scene, resetCam);
      setBadge(data.metrics);
    }
  } catch (err) {
    setBadge(null, 'recompute unavailable (gateway required)');
  } finally {
    inflight = false;
    if (pendingRecompute) { pendingRecompute = false; runRecompute(); }
  }
}

function scheduleRecompute() {
  clearTimeout(debounceTimer);
  debounceTimer = setTimeout(runRecompute, 35);
}

function syncKnobInputs() {
  for (const [k, el] of Object.entries(uiRefs.sliders)) {
    el.input.value = String(knobState.params[k]);
    el.val.textContent = Number(knobState.params[k]).toFixed(el.dec);
  }
  for (const [k, input] of Object.entries(uiRefs.bools)) input.checked = !!knobState.params[k];
  uiRefs.presetSel.value = knobState.preset;
}

function knobLabel(spec) {
  return spec.citation ? `${spec.key} (${spec.citation})` : spec.key;
}

function buildSlider(parent, spec) {
  const ui = spec.ui;
  const wrap = document.createElement('div');
  wrap.style.marginTop = '6px';
  const hdr = document.createElement('div');
  hdr.className = 'row';
  const lbl = document.createElement('span');
  lbl.textContent = knobLabel(spec);
  const val = document.createElement('span');
  val.className = 'val';
  val.textContent = Number(knobState.params[spec.key]).toFixed(ui.decimals);
  hdr.append(lbl, val);
  const inp = document.createElement('input');
  inp.type = 'range';
  inp.min = String(ui.min);
  inp.max = String(ui.max);
  inp.step = String(ui.step);
  inp.value = String(knobState.params[spec.key]);
  inp.addEventListener('input', () => {
    knobState.params[spec.key] = +inp.value;
    val.textContent = (+inp.value).toFixed(ui.decimals);
    scheduleRecompute();
  });
  wrap.append(hdr, inp);
  parent.appendChild(wrap);
  uiRefs.sliders[spec.key] = { input: inp, val, dec: ui.decimals };
}

function buildBool(parent, spec) {
  const ctl = check(knobLabel(spec), !!knobState.params[spec.key], (on) => {
    knobState.params[spec.key] = on;
    scheduleRecompute();
  });
  parent.appendChild(ctl.label);
  uiRefs.bools[spec.key] = ctl.input;
}

function buildSchemaControl(parent, spec) {
  if (spec.type === 'bool') buildBool(parent, spec);
  else buildSlider(parent, spec);
}

function buildPresetSelect(body) {
  const pg = grp(body, 'Scene preset');
  pg.style.borderTop = 'none';
  pg.style.marginTop = '0';
  pg.style.paddingTop = '0';
  const sel = document.createElement('select');
  sel.style.marginTop = '4px';
  for (const p of PRESETS) {
    const opt = document.createElement('option');
    opt.value = p.id;
    opt.textContent = p.label + (p.available === false ? ' (missing data)' : '');
    opt.disabled = p.available === false;
    opt.title = p.available === false ? (p.fetch || 'data file missing') : (p.chart || '');
    sel.appendChild(opt);
  }
  sel.addEventListener('change', () => {
    knobState.preset = sel.value;
    runRecompute();
  });
  pg.appendChild(sel);
  for (const p of PRESETS.filter((row) => row.available === false)) {
    const missing = document.createElement('div');
    missing.className = 'muted';
    missing.style.cssText = 'margin-top:4px;white-space:normal;overflow-wrap:anywhere';
    missing.textContent = p.label + ' — fetch: ' + (p.fetch || 'data file missing') +
      (p.source ? ' (source: ' + p.source + ')' : '');
    pg.appendChild(missing);
  }
  uiRefs.presetSel = sel;
}

function buildSchemaGroups(body) {
  const groups = new Map();
  for (const spec of schemaUiSpecs(knobState.schema)) {
    const title = spec.ui.group || 'Parameters';
    if (!groups.has(title)) groups.set(title, grp(body, title));
    buildSchemaControl(groups.get(title), spec);
  }
}

function buildReset(body) {
  const qg = grp(body, 'Quick presets');
  const row = document.createElement('div');
  row.style.cssText = 'display:flex;gap:5px;margin-top:5px';
  const btn = document.createElement('button');
  btn.className = 'btn';
  btn.textContent = 'Schema defaults';
  btn.addEventListener('click', () => {
    knobState.params = schemaParams(knobState.schema);
    syncKnobInputs();
    runRecompute();
  });
  row.appendChild(btn);
  qg.appendChild(row);
}

function buildCompareLayers(body) {
  const lg = grp(body, 'Compare layers');
  lg.append(
    check('Held-out truth (50m)', true, (on) => setLayerVisible('truth/holdout', on), '#00ff88').label,
    check('Naive P1', true, (on) => setLayerVisible('naive/isobath', on), '#ff6b6b').label,
    check('Synthetic (live)', true, (on) => setLayerVisible('synthetic/live', on), '#38bdf8').label,
  );
}

function buildKnobsPanel() {
  uiRefs.sliders = {};
  uiRefs.bools = {};
  const hdr = document.createElement('h1');
  hdr.textContent = 'Geomorph Knobs (#159)';
  const toggleBtn = document.createElement('button');
  toggleBtn.className = 'btn';
  toggleBtn.style.flex = '0 0 auto';
  toggleBtn.textContent = '−';
  hdr.appendChild(toggleBtn);
  knobsRoot.appendChild(hdr);

  const body = document.createElement('div');
  knobsRoot.appendChild(body);
  toggleBtn.addEventListener('click', () => {
    const collapsed = body.style.display === 'none';
    body.style.display = collapsed ? '' : 'none';
    toggleBtn.textContent = collapsed ? '−' : '+';
  });

  buildPresetSelect(body);
  buildSchemaGroups(body);
  buildReset(body);
  buildCompareLayers(body);

  const badge = document.createElement('div');
  badge.className = 'badge';
  body.appendChild(badge);
  uiRefs.badge = badge;
  setBadge(null);
}

function buildSchemaError(err) {
  knobsRoot.innerHTML = '';
  const badge = document.createElement('div');
  badge.className = 'badge';
  badge.innerHTML = `<span class="muted">${err.message}; live knobs require the gateway.</span>`;
  knobsRoot.appendChild(badge);
}

// --- init ---------------------------------------------------------------------------------------
async function initViewer() {
  PRESETS = await fetchPresets();
  const first = firstAvailablePreset();
  knobState.preset = first ? first.id : null;
  try {
    knobState.schema = await fetchSchema();
    knobState.params = schemaParams(knobState.schema);
    buildKnobsPanel();
  } catch (err) {
    buildSchemaError(err);
  }

  const urlParams = new URLSearchParams(location.search);
  const urlPreset = urlParams.get('preset');
  const urlRow = PRESETS.find((p) => p.id === urlPreset);
  if (urlRow && urlRow.available !== false) {
    knobState.preset = urlPreset;
    if (knobState.schema) syncKnobInputs();
    if (knobState.schema) runRecompute();
  } else if (window.LEADLINE_PROBE) {
    loadScene(window.LEADLINE_PROBE, true);
  } else if (knobState.schema) {
    syncKnobInputs();
    runRecompute();
  }
}

initViewer();

addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight;
  camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight);
});
(function animate() {
  requestAnimationFrame(animate);
  controls.update();
  renderer.render(scene, camera);
})();
