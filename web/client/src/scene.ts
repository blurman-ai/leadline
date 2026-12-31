import { depthColor01, hexToRgb01 } from '@leadline/visual-tokens';

import type { ProbeGrid, ProbeScene, ProbeSurface, Rgba, Vec2 } from './types';

export interface ChartProjection {
  originX: number;
  originY: number;
  toLonLat(point: Vec2): [number, number];
  fromLonLat(lonLat: readonly [number, number]): Vec2;
  centerLonLat(): [number, number];
}


const focusBounds = new WeakMap<ProbeScene, [number, number, number, number]>();

/** Asked for at every vertex of the 3D view, so it goes through the scene once only. */
export function sceneFocusBounds(scene: ProbeScene): [number, number, number, number] {
  const known = focusBounds.get(scene) ?? findFocusBounds(scene);
  focusBounds.set(scene, known);
  return known;
}

function findFocusBounds(scene: ProbeScene): [number, number, number, number] {
  let xmin = Number.POSITIVE_INFINITY;
  let ymin = Number.POSITIVE_INFINITY;
  let xmax = Number.NEGATIVE_INFINITY;
  let ymax = Number.NEGATIVE_INFINITY;
  for (const surface of scene.surfaces ?? []) {
    for (const vertex of surface.vertices) {
      xmin = Math.min(xmin, vertex[0]);
      ymin = Math.min(ymin, vertex[1]);
      xmax = Math.max(xmax, vertex[0]);
      ymax = Math.max(ymax, vertex[1]);
    }
  }
  for (const grid of scene.grids ?? []) {
    xmin = Math.min(xmin, grid.x0);
    ymin = Math.min(ymin, grid.y0);
    xmax = Math.max(xmax, grid.x0 + (grid.nx - 1) * grid.dx);
    ymax = Math.max(ymax, grid.y0 + (grid.ny - 1) * grid.dy);
  }
  if (Number.isFinite(xmin) && Number.isFinite(ymin) && xmax >= xmin && ymax >= ymin) return [xmin, ymin, xmax, ymax];
  return [scene.bbox[0], scene.bbox[1], scene.bbox[2], scene.bbox[3]];
}

const metresPerDegreeX = 111320;
const metresPerDegreeY = 110540;

export function makeChartProjection(scene: ProbeScene): ChartProjection {
  const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
  const originX = (xmin + xmax) / 2;
  const originY = (ymin + ymax) / 2;
  return {
    originX,
    originY,
    toLonLat: ([x, y]) => [(x - originX) / metresPerDegreeX, (y - originY) / metresPerDegreeY],
    fromLonLat: ([lon, lat]) => [originX + lon * metresPerDegreeX, originY + lat * metresPerDegreeY],
    centerLonLat: () => [0, 0],
  };
}

export function rgba(hex: string | undefined, alpha = 255): Rgba {
  if (!hex) return [23, 40, 50, alpha];
  try {
    const [r, g, b] = hexToRgb01(hex);
    return [Math.round(r * 255), Math.round(g * 255), Math.round(b * 255), alpha];
  } catch {
    return [23, 40, 50, alpha];
  }
}

export function depthRgba(depth: number, zmin: number, zmax: number, alpha = 235): Rgba {
  const rgb = depthColor01(depth, zmin, zmax);
  return [Math.round(rgb[0] * 255), Math.round(rgb[1] * 255), Math.round(rgb[2] * 255), alpha];
}

export function sceneDepthRange(scene: ProbeScene): [number, number] {
  let zmin = Number.POSITIVE_INFINITY;
  let zmax = Number.NEGATIVE_INFINITY;
  for (const surface of scene.surfaces ?? []) {
    for (const depth of surface.z) {
      if (!Number.isFinite(depth)) continue;
      zmin = Math.min(zmin, depth);
      zmax = Math.max(zmax, depth);
    }
  }
  for (const grid of scene.grids ?? []) {
    for (const depth of grid.z) {
      if (!Number.isFinite(depth)) continue;
      zmin = Math.min(zmin, depth);
      zmax = Math.max(zmax, depth);
    }
  }
  if (!Number.isFinite(zmin) || !Number.isFinite(zmax)) {
    zmin = scene.bbox[4];
    zmax = scene.bbox[5];
  }
  return zmax > zmin ? [zmin, zmax] : [zmin, zmin + 1];
}

export function sceneSpan(scene: ProbeScene): number {
  const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
  return Math.max(1, xmax - xmin, ymax - ymin);
}


export function sceneMeanDepth(scene: ProbeScene): number {
  const surfaces = scene.surfaces?.length ? scene.surfaces : (scene.grids ?? []).map(gridToSurface);
  let sum = 0;
  let count = 0;
  for (const surface of surfaces) {
    for (const depth of surface.z) {
      if (!Number.isFinite(depth)) continue;
      sum += depth;
      count += 1;
    }
  }
  if (count) return sum / count;
  const [zmin, zmax] = sceneDepthRange(scene);
  return (zmin + zmax) / 2;
}

export function surfaceConfidence(surface: ProbeSurface, index: number): number {
  const values = surface._CONFIDENCE ?? surface.confidence;
  const value = values?.[index];
  return typeof value === "number" && Number.isFinite(value) ? Math.min(1, Math.max(0, value)) : 1;
}

export const evidenceNames = ['assumed', 'bounded', 'measured', 'land'] as const;
const landEvidence = 3;

/** Confidence of one triangle: the engine's own value, else the least of its corners. */
export function faceConfidence(surface: ProbeSurface, face: number): number {
  const value = surface._FACE_CONFIDENCE?.[face];
  if (typeof value === 'number' && Number.isFinite(value)) return Math.min(1, Math.max(0, value));
  return Math.min(...(surface.triangles[face] ?? []).map((index) => surfaceConfidence(surface, index)));
}

export function isLandFace(surface: ProbeSurface, face: number): boolean {
  return surface._FACE_EVIDENCE?.[face] === landEvidence;
}

export function hasConfidence(surface: ProbeSurface): boolean {
  return (surface._CONFIDENCE ?? surface.confidence) !== undefined;
}

export function hasSupport(surface: ProbeSurface): boolean {
  return surface._SUPPORT !== undefined && surface._SUPPORT.length === surface.vertices.length;
}

/** Three vertices of a support mesh and the triangle of the surface they belong to. */
export interface SurfacePart {
  corners: [number, number, number];
  face: number;
}

/** The surface cut at its support midpoints. The shape is the same: a midpoint lies on its edge. */
export interface SupportMesh {
  vertices: Vec2[];
  z: number[];
  support: number[];
  parts: SurfacePart[];
}

const supportMeshes = new WeakMap<ProbeSurface, SupportMesh>();

/** Cuts as src/export/support_midpoints.h says: at the edge with the first midpoint, then the same with both halves. */
export function supportMesh(surface: ProbeSurface): SupportMesh {
  const known = supportMeshes.get(surface);
  if (known) return known;
  const count = surface.vertices.length;
  const midpoints = surface._SUPPORT_MIDPOINTS ?? [];
  const mesh: SupportMesh = {
    vertices: [...surface.vertices],
    z: [...surface.z],
    support: hasSupport(surface) ? [...surface._SUPPORT!] : new Array<number>(count).fill(1),
    parts: [],
  };
  const total = count + midpoints.length;
  const key = (a: number, b: number) => Math.min(a, b) * total + Math.max(a, b);
  const middle = new Map<number, number>();
  for (const [a, b, support] of midpoints) {
    const [pa, pb] = [mesh.vertices[a]!, mesh.vertices[b]!];
    middle.set(key(a, b), mesh.vertices.length);
    mesh.vertices.push([(pa[0] + pb[0]) / 2, (pa[1] + pb[1]) / 2]);
    mesh.z.push((mesh.z[a]! + mesh.z[b]!) / 2);
    mesh.support.push(support);
  }
  const cut = (corners: [number, number, number], face: number): void => {
    let first = total;
    let side = 0;
    for (let k = 0; k < 3 && middle.size > 0; k += 1) {
      const at = middle.get(key(corners[k]!, corners[(k + 1) % 3]!)) ?? total;
      if (at < first) [first, side] = [at, k];
    }
    if (first === total) {
      mesh.parts.push({ corners, face });
      return;
    }
    const opposite = corners[(side + 2) % 3]!;
    cut([corners[side]!, first, opposite], face);
    cut([first, corners[(side + 1) % 3]!, opposite], face);
  };
  surface.triangles.forEach((triangle, face) => cut(triangle, face));
  supportMeshes.set(surface, mesh);
  return mesh;
}

export function gridToSurface(grid: ProbeGrid): ProbeSurface {
  const vertices: Vec2[] = [];
  const z: number[] = [];
  for (let j = 0; j < grid.ny; j += 1) {
    for (let i = 0; i < grid.nx; i += 1) {
      vertices.push([grid.x0 + i * grid.dx, grid.y0 + j * grid.dy]);
      z.push(grid.z[j * grid.nx + i] ?? Number.NaN);
    }
  }
  const triangles: [number, number, number][] = [];
  for (let j = 0; j + 1 < grid.ny; j += 1) {
    for (let i = 0; i + 1 < grid.nx; i += 1) {
      const a = j * grid.nx + i;
      triangles.push([a, a + 1, a + grid.nx], [a + 1, a + 1 + grid.nx, a + grid.nx]);
    }
  }
  return grid.stage === undefined
    ? { name: grid.name, vertices, triangles, z }
    : { name: grid.name, stage: grid.stage, vertices, triangles, z };
}

export function displaySurfaces(scene: ProbeScene): ProbeSurface[] {
  return [...(scene.grids ?? []).map(gridToSurface), ...(scene.surfaces ?? [])];
}

export function defaultLayerVisible(name: string, surfaceIndex: number): boolean {
  if (name.startsWith('surface/')) return surfaceIndex === 0;
  if (name.startsWith('dem/') || name.startsWith('truth/')) return false;
  return true;
}

export function layerGroup(name: string): [string, string] {
  const slash = name.indexOf('/');
  return slash > 0 ? [name.slice(0, slash), name.slice(slash + 1)] : ['scene', name];
}

export function isSyntheticIsobathLayer(name: string): boolean {
  return name === 'synthetic/isobaths' || name.startsWith('synthetic/') || name.startsWith('iso/');
}

/** Synthetic isobaths whose course is assumed, not supported by the chart. */
export function isAssumedIsobathLayer(name: string): boolean {
  return name === 'synthetic/assumed';
}

export function finiteScene(scene: ProbeScene): boolean {
  return Array.isArray(scene.bbox) && scene.bbox.length === 6 && scene.bbox.every(Number.isFinite);
}
