// Чистое «чтение поверхности» (106): глубина наив-дисплей-меша вдоль мировой линии A->B, барицентрической
// интерполяцией по треугольнику под точкой. НЕ новая геометрия — тот же P1-план, что C++ sampleDepth по
// базовому TIN (наив-дисплей = базовые грани, k=1). Один источник для интерактивного разреза И golden-
// паритет-теста (node), чтобы JS не «считал своё». Без three.js/DOM -> импортируется и в браузере, и в node.

// Барицентрические веса точки (px,py) в треугольнике ABC (мировые координаты). null = вырожденный.
function bary(ax, ay, bx, by, cx, cy, px, py) {
  const d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
  if (d === 0) return null;
  const wa = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / d;
  const wb = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / d;
  return [wa, wb, 1 - wa - wb];
}

// Глубина наив-поверхности surf={vertices,triangles,z} в мировой точке (x,y) или null (вне меша).
// eps допускает точки на ребре/вершине (P1 непрерывна -> сосед даёт ту же глубину).
export function sampleAt(surf, x, y) {
  const V = surf.vertices, T = surf.triangles, Z = surf.z, eps = -1e-9;
  for (let k = 0; k < T.length; k++) {
    const [a, b, c] = T[k];
    const w = bary(V[a][0], V[a][1], V[b][0], V[b][1], V[c][0], V[c][1], x, y);
    if (w && w[0] >= eps && w[1] >= eps && w[2] >= eps) {
      return w[0] * Z[a] + w[1] * Z[b] + w[2] * Z[c];
    }
  }
  return null;
}

// Профиль глубина-vs-расстояние вдоль A->B (n делений). Off-mesh точки пропускаются (как C++ golden).
export function sampleProfile(surf, ax, ay, bx, by, n) {
  const out = [], dx = bx - ax, dy = by - ay, len = Math.hypot(dx, dy);
  for (let i = 0; i <= n; i++) {
    const t = i / n, wx = ax + t * dx, wy = ay + t * dy, z = sampleAt(surf, wx, wy);
    if (z !== null) out.push({ dist: t * len, depth: z, wx, wy });
  }
  return out;
}
