// Pure "surface reading" (106): naive display mesh depth along world line A->B, barycentric
// interpolation within triangle under point. NOT new geometry — same P1 plan as C++ sampleDepth over
// base TIN (naive display = base faces, k=1). Single source for interactive section AND golden
// parity test (node), so JS doesn't "compute its own". No three.js/DOM -> imports in browser and node.

// Barycentric weights of point (px,py) in triangle ABC (world coordinates). null = degenerate.
function bary(ax, ay, bx, by, cx, cy, px, py) {
  const d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy);
  if (d === 0) return null;
  const wa = ((by - cy) * (px - cx) + (cx - bx) * (py - cy)) / d;
  const wb = ((cy - ay) * (px - cx) + (ax - cx) * (py - cy)) / d;
  return [wa, wb, 1 - wa - wb];
}

// Depth of naive surface surf={vertices,triangles,z} at world point (x,y) or null (outside mesh).
// eps allows points on edge/vertex (P1 continuous -> neighbor gives same depth).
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

// Profile depth-vs-distance along A->B (n divisions). Off-mesh points skipped (as C++ golden).
export function sampleProfile(surf, ax, ay, bx, by, n) {
  const out = [], dx = bx - ax, dy = by - ay, len = Math.hypot(dx, dy);
  for (let i = 0; i <= n; i++) {
    const t = i / n, wx = ax + t * dx, wy = ay + t * dy, z = sampleAt(surf, wx, wy);
    if (z !== null) out.push({ dist: t * len, depth: z, wx, wy });
  }
  return out;
}
