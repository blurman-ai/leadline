import { displaySurfaces, supportMesh } from './scene';
import type { ProbeGrid, ProbeScene, ProbeSurface, SectionPoints, Vec2, Vec3 } from './types';

export interface SurfaceSectionSample {
  s: number;
  x: number;
  y: number;
  depth: number | null;
  /** How near the charted depths are, 1 on them. */
  support: number;
}

export interface SurfaceSection {
  name: string;
  color?: string | undefined;
  samples: SurfaceSectionSample[];
}

export interface ContourCrossing {
  s: number;
  level: number;
}

export interface SectionProfile {
  lengthM: number;
  surfaces: SurfaceSection[];
  contourCrossings: ContourCrossing[];
  sampledPoints: number;
}

function lerp(a: number, b: number, t: number): number {
  return a + (b - a) * t;
}

function pointAt(line: SectionPoints, t: number): Vec2 {
  return [lerp(line.a[0], line.b[0], t), lerp(line.a[1], line.b[1], t)];
}

function barycentric(vertices: readonly Vec2[], triangle: [number, number, number], x: number, y: number): Vec3 | null {
  const [ia, ib, ic] = triangle;
  const a = vertices[ia];
  const b = vertices[ib];
  const c = vertices[ic];
  if (!a || !b || !c) return null;
  const v0x = c[0] - a[0];
  const v0y = c[1] - a[1];
  const v1x = b[0] - a[0];
  const v1y = b[1] - a[1];
  const v2x = x - a[0];
  const v2y = y - a[1];
  const den = v0x * v1y - v1x * v0y;
  if (Math.abs(den) < 1e-12) return null;
  const u = (v2x * v1y - v1x * v2y) / den;
  const v = (v0x * v2y - v2x * v0y) / den;
  return [u, v, 1 - u - v];
}

export function interpolateSurface(surface: ProbeSurface, x: number, y: number): { depth: number; support: number } | null {
  const tolerance = 1e-8;
  const mesh = supportMesh(surface);
  for (const { corners: triangle } of mesh.parts) {
    const weights = barycentric(mesh.vertices, triangle, x, y);
    if (!weights) continue;
    const [wc, wb, wa] = weights;
    if (wa < -tolerance || wb < -tolerance || wc < -tolerance) continue;
    const [ia, ib, ic] = triangle;
    const za = mesh.z[ia];
    const zb = mesh.z[ib];
    const zc = mesh.z[ic];
    if (za === undefined || zb === undefined || zc === undefined) continue;
    if (!Number.isFinite(za) || !Number.isFinite(zb) || !Number.isFinite(zc)) continue;
    if (wa === undefined || wb === undefined || wc === undefined) continue;
    const depth = wa * za + wb * zb + wc * zc;
    const support = wa * mesh.support[ia]! + wb * mesh.support[ib]! + wc * mesh.support[ic]!;
    return { depth, support };
  }
  return null;
}

export function interpolateGrid(grid: ProbeGrid, x: number, y: number): number | null {
  const gx = (x - grid.x0) / grid.dx;
  const gy = (y - grid.y0) / grid.dy;
  if (gx < 0 || gy < 0 || gx > grid.nx - 1 || gy > grid.ny - 1) return null;
  const i = Math.min(grid.nx - 2, Math.max(0, Math.floor(gx)));
  const j = Math.min(grid.ny - 2, Math.max(0, Math.floor(gy)));
  const tx = Math.min(1, Math.max(0, gx - i));
  const ty = Math.min(1, Math.max(0, gy - j));
  const at = (ii: number, jj: number) => grid.z[jj * grid.nx + ii];
  const z00 = at(i, j);
  const z10 = at(i + 1, j);
  const z01 = at(i, j + 1);
  const z11 = at(i + 1, j + 1);
  if (z00 === undefined || z10 === undefined || z01 === undefined || z11 === undefined) return null;
  if (![z00, z10, z01, z11].every(Number.isFinite)) return null;
  return lerp(lerp(z00, z10, tx), lerp(z01, z11, tx), ty);
}

export function sampleSurfaceLine(surface: ProbeSurface, line: SectionPoints, count: number): SurfaceSectionSample[] {
  const length = Math.hypot(line.b[0] - line.a[0], line.b[1] - line.a[1]);
  const samples: SurfaceSectionSample[] = [];
  for (let k = 0; k < count; k += 1) {
    const t = count === 1 ? 0 : k / (count - 1);
    const [x, y] = pointAt(line, t);
    const hit = interpolateSurface(surface, x, y);
    samples.push({
      s: t * length,
      x,
      y,
      depth: hit?.depth ?? null,
      support: hit?.support ?? 1,
    });
  }
  return samples;
}

function segmentIntersection(a: Vec2, b: Vec2, c: Vec2, d: Vec2): number | null {
  const rx = b[0] - a[0];
  const ry = b[1] - a[1];
  const sx = d[0] - c[0];
  const sy = d[1] - c[1];
  const den = rx * sy - ry * sx;
  if (Math.abs(den) < 1e-12) return null;
  const qpx = c[0] - a[0];
  const qpy = c[1] - a[1];
  const t = (qpx * sy - qpy * sx) / den;
  const u = (qpx * ry - qpy * rx) / den;
  return t >= -1e-9 && t <= 1 + 1e-9 && u >= -1e-9 && u <= 1 + 1e-9 ? Math.min(1, Math.max(0, t)) : null;
}

export function contourCrossings(scene: ProbeScene, line: SectionPoints, visible: Readonly<Record<string, boolean>>): ContourCrossing[] {
  const length = Math.hypot(line.b[0] - line.a[0], line.b[1] - line.a[1]);
  const crossings: ContourCrossing[] = [];
  for (const layer of scene.layers ?? []) {
    if (layer.name !== 'map/contours' || visible[layer.name] === false || layer.kind !== 'line') continue;
    for (const prim of layer.prims) {
      for (let i = 0; i + 1 < prim.pts.length; i += 2) {
        const p = prim.pts[i];
        const q = prim.pts[i + 1];
        if (!p || !q) continue;
        const t = segmentIntersection(line.a, line.b, [p[0], p[1]], [q[0], q[1]]);
        if (t !== null) crossings.push({ s: t * length, level: (p[2] + q[2]) / 2 });
      }
    }
  }
  crossings.sort((a, b) => a.s - b.s || a.level - b.level);
  return crossings.filter((row, index) => {
    const previous = crossings[index - 1];
    return index === 0 || !previous || Math.abs(row.s - previous.s) > length * 1e-6;
  });
}

export function buildSectionProfile(
  scene: ProbeScene,
  line: SectionPoints,
  visibleSurfaceNames: ReadonlySet<string>,
  visibleLayers: Readonly<Record<string, boolean>>,
  sampleCount = 160,
): SectionProfile {
  const lengthM = Math.hypot(line.b[0] - line.a[0], line.b[1] - line.a[1]);
  const surfaces: SurfaceSection[] = [];
  for (const surface of displaySurfaces(scene)) {
    if (!visibleSurfaceNames.has(surface.name)) continue;
    surfaces.push({ name: surface.name, color: surface.color, samples: sampleSurfaceLine(surface, line, sampleCount) });
  }
  return {
    lengthM,
    surfaces,
    contourCrossings: contourCrossings(scene, line, visibleLayers),
    sampledPoints: sampleCount,
  };
}
