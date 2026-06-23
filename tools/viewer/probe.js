// leadline probe overlay (085) — ЧИСТАЯ ВИЗУАЛИЗАЦИЯ. Рисует слои/стадии/ориентиры из
// window.LEADLINE_PROBE (то, что нарисовал САМ ПАЙПЛАЙН) в ОБЩУЮ панель вьювера. Поверхность ведёт
// viewer.js. Панель слоёв собирается автоматически из layers (никакого хардкода фич).
import * as THREE from 'three';

// Один слой -> THREE.Group из его примитивов (мировые координаты через ctx.pos).
function buildLayer(ly, ctx) {
  const g = new THREE.Group();
  for (const pr of ly.prims) {
    const color = new THREE.Color(pr.color || '#ffffff');
    g.add(buildPrim(ly.kind, pr, color, ctx));
  }
  return g;
}

function toVecs(pts, pos) { return pts.map((p) => pos(p[0], p[1], p[2])); }

function buildPrim(kind, pr, color, ctx) {
  const v = toVecs(pr.pts, ctx.pos);
  if (kind === 'points') {
    const size = (pr.size || 3) * ctx.span * 0.0012;
    return new THREE.Points(new THREE.BufferGeometry().setFromPoints(v), new THREE.PointsMaterial({ color, size,
      map: ctx.disc(), transparent: true, alphaTest: 0.5, depthWrite: false }));
  }
  if (kind === 'line') return new THREE.LineSegments(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color }));
  if (kind === 'polyline') return new THREE.Line(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.LineBasicMaterial({ color }));
  if (kind === 'arrow') return buildArrows(v, color);
  if (kind === 'faces') return new THREE.Mesh(new THREE.BufferGeometry().setFromPoints(v),
    new THREE.MeshBasicMaterial({ color, transparent: true, opacity: 0.4, side: THREE.DoubleSide, depthWrite: false }));
  if (kind === 'label') return buildLabel(pr, v[0]);
  return new THREE.Group();
}

function buildArrows(v, color) {
  const g = new THREE.Group();
  for (let i = 0; i + 1 < v.length; i += 2) {
    const dir = v[i + 1].clone().sub(v[i]); const len = dir.length() || 1e-6;
    g.add(new THREE.ArrowHelper(dir.normalize(), v[i], len, color.getHex(), len * 0.3, len * 0.2));
  }
  return g;
}

function buildLabel(pr, at) {
  const c = document.createElement('canvas'); c.width = 256; c.height = 64;
  const x = c.getContext('2d'); x.font = '32px system-ui'; x.fillStyle = '#fff'; x.fillText(pr.label || '', 4, 40);
  const sp = new THREE.Sprite(new THREE.SpriteMaterial({ map: new THREE.CanvasTexture(c), depthWrite: false }));
  sp.position.copy(at); sp.scale.set(40, 10, 1);
  return sp;
}

// Камера-твин к ориентиру (мировая точка at + радиус): таргет переезжает, камера держит ракурс.
function flyTo(ctx, at, radius) {
  const target = ctx.pos(at[0], at[1], at[2]);
  const dir = ctx.camera.position.clone().sub(ctx.controls.target).normalize();
  const dist = Math.max(radius * 2.5, ctx.span * 0.05);
  tween(ctx, ctx.controls.target.clone(), target, ctx.camera.position.clone(), target.clone().add(dir.multiplyScalar(dist)));
}

function tween(ctx, t0, t1, c0, c1) {
  const dur = 600, start = performance.now();
  function step(now) {
    const k = Math.min(1, (now - start) / dur);
    const e = k < 0.5 ? 2 * k * k : 1 - Math.pow(-2 * k + 2, 2) / 2;
    ctx.controls.target.lerpVectors(t0, t1, e); ctx.camera.position.lerpVectors(c0, c1, e); ctx.controls.update();
    if (k < 1) requestAnimationFrame(step);
  }
  requestAnimationFrame(step);
}

// Pick (Q1): двойной клик -> подлёт к точке поверхности; Shift+клик -> запись координат+заметки.
function installPicking(ctx, statusEl) {
  const ray = new THREE.Raycaster();
  const pickAt = (ev) => {
    const m = new THREE.Vector2((ev.clientX / innerWidth) * 2 - 1, -(ev.clientY / innerHeight) * 2 + 1);
    ray.setFromCamera(m, ctx.camera);
    const hit = ray.intersectObject(ctx.surfaceMesh, false)[0];
    return hit ? hit.point : null;
  };
  ctx.dom.addEventListener('dblclick', (ev) => { const p = pickAt(ev); if (p) tweenToPoint(ctx, p); });
  ctx.dom.addEventListener('click', (ev) => {
    if (!ev.shiftKey) return;
    const p = pickAt(ev); if (p) sendFeedback(ctx.worldFromScene(p), statusEl);
  });
}

function tweenToPoint(ctx, scenePt) {
  const dir = ctx.camera.position.clone().sub(ctx.controls.target).normalize();
  const dist = ctx.camera.position.distanceTo(ctx.controls.target);
  tween(ctx, ctx.controls.target.clone(), scenePt, ctx.camera.position.clone(), scenePt.clone().add(dir.multiplyScalar(dist)));
}

function sendFeedback(world, statusEl) {
  const note = prompt('Заметка к точке (мировые ' + world.map((n) => n.toFixed(1)).join(', ') + '):');
  if (note === null) return;
  const rec = { x: world[0], y: world[1], depth: world[2], note };
  fetch('/feedback', { method: 'POST', body: JSON.stringify(rec) })
    .then((r) => { statusEl.textContent = r.ok ? 'feedback -> feedback.json' : 'нет эндпоинта — в буфере'; })
    .catch(() => { navigator.clipboard?.writeText(JSON.stringify(rec)); statusEl.textContent = 'нет сервера — JSON в буфере'; });
}

function section(panel, title) {
  const d = document.createElement('div'); d.className = 'grp';
  const h = document.createElement('strong'); h.textContent = title; d.appendChild(h); panel.appendChild(d);
  return d;
}

function check(label, on, cb, color) {
  const l = document.createElement('label');
  const c = document.createElement('input'); c.type = 'checkbox'; c.checked = on;
  c.addEventListener('change', () => cb(c.checked));
  l.appendChild(c);
  if (color) { const sw = document.createElement('span'); sw.className = 'sw'; sw.style.background = color; l.appendChild(sw); }
  l.appendChild(document.createTextNode(' ' + label));
  return l;
}

export function initProbe(ctx) {
  const P = window.LEADLINE_PROBE;
  if (!P || !P.layers) return;
  ctx.controls.zoomToCursor = true; // колесо приближает к точке под курсором (боль №4)
  const panel = ctx.panelEl;

  // слои: строим объекты + дерево чекбоксов (группа/подпись). Вайрфрейм/сетки по умолчанию выкл.
  const groups = [];
  for (const ly of P.layers) {
    const slash = ly.name.indexOf('/');
    groups.push({ ly, group: slash > 0 ? ly.name.slice(0, slash) : ly.name,
      sub: slash > 0 ? ly.name.slice(slash + 1) : ly.name, stage: ly.stage,
      color: (ly.prims[0] && ly.prims[0].color) || '#fff', obj: null,
      on: ly.kind !== 'line' && !ly.name.includes('truth') });
  }
  const stageOn = {}; (P.stages || []).forEach((s) => { stageOn[s] = true; });
  const apply = () => { for (const g of groups) g.obj.visible = g.on && stageOn[g.stage] !== false; };
  const build = () => {
    for (const g of groups) { if (g.obj) ctx.scene.remove(g.obj); g.obj = buildLayer(g.ly, ctx); ctx.scene.add(g.obj); }
    apply();
  };
  build();
  window.__probeRelayout = build; // viewer.js дёргает при смене vexag (позиции пересобрать)

  if ((P.stages || []).length) {
    const box = section(panel, 'Стадии');
    for (const s of P.stages) box.appendChild(check(s, true, (on) => { stageOn[s] = on; apply(); }));
  }
  const tree = section(panel, 'Слои (нарисованы пайплайном)');
  const byGroup = {};
  for (const g of groups) (byGroup[g.group] ||= []).push(g);
  for (const gname of Object.keys(byGroup)) {
    const h = document.createElement('div'); h.style.cssText = 'margin:6px 0 2px;color:#9fb0c0;font-weight:600';
    h.textContent = gname; tree.appendChild(h);
    for (const g of byGroup[gname]) tree.appendChild(check(g.sub, g.on, (on) => { g.on = on; apply(); }, g.color));
  }
  addLandmarks(panel, P, ctx);
  const st = section(panel, 'Обратная связь');
  const status = document.createElement('div'); status.textContent = 'Shift+клик по поверхности — заметка';
  st.appendChild(status);
  installPicking(ctx, status);
}

function addLandmarks(panel, P, ctx) {
  if (!P.landmarks || !P.landmarks.length) return;
  const box = section(panel, 'Лети сюда');
  const sel = document.createElement('select'); sel.style.width = '100%';
  sel.innerHTML = '<option value="-1">— ориентир —</option>';
  P.landmarks.forEach((l, i) => { sel.innerHTML += `<option value="${i}">${l.name}</option>`; });
  sel.addEventListener('change', () => { const i = +sel.value; if (i >= 0) flyTo(ctx, P.landmarks[i].at, P.landmarks[i].radius); });
  box.appendChild(sel);
}
