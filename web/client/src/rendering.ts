import { COORDINATE_SYSTEM, type LayersList, type Position } from '@deck.gl/core';
import { PathStyleExtension } from '@deck.gl/extensions';
import { LineLayer, PathLayer, ScatterplotLayer, SolidPolygonLayer, TextLayer } from '@deck.gl/layers';

import { confidenceHatchOpacity, tokens } from '@leadline/visual-tokens';

import {
  confidenceRgba,
  depthRgba,
  displaySurfaces,
  evidenceNames,
  faceConfidence,
  hasConfidence,
  isAssumedIsobathLayer,
  isLandFace,
  layerGroup,
  rgba,
  sceneDepthRange,
  sceneFocusBounds,
} from './scene';
import type { ChartProjection } from './scene';
import type { ProbeLayer, ProbePrimitive, ProbeScene, ProbeSurface, Rgba, SectionPoints, Vec2, Vec3 } from './types';

export type RenderMode = 'plan' | 'orbit';

export interface RenderOptions {
  mode: RenderMode;
  projection: ChartProjection;
  visible: Readonly<Record<string, boolean>>;
  wireframe: boolean;
  confidenceEncoding: boolean;
  /** Colour the surface by confidence instead of depth. */
  confidenceMap?: boolean;
  verticalExaggeration: number;
  section?: SectionPoints | null;
  sliceLevel?: number | null;
  idPrefix: string;
}

interface TriangleDatum {
  polygon: Position[];
  fillColor: Rgba;
  lineColor: Rgba;
  label: string;
}

interface LineDatum {
  sourcePosition: Position;
  targetPosition: Position;
  color: Rgba;
  width: number;
  label: string;
}

interface PathDatum {
  path: Position[];
  color: Rgba;
  width: number;
  label: string;
}

interface PointDatum {
  position: Position;
  color: Rgba;
  radius: number;
  label: string;
}

function centered(scene: ProbeScene, point: Vec2, depth: number, verticalExaggeration: number): Position {
  const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
  const zmin = scene.bbox[4];
  const zmax = scene.bbox[5];
  const cx = (xmin + xmax) / 2;
  const cy = (ymin + ymax) / 2;
  const zref = (zmin + zmax) / 2;
  return [point[0] - cx, point[1] - cy, (zref - depth) * verticalExaggeration];
}

function displayPosition(
  mode: RenderMode,
  scene: ProbeScene,
  projection: ChartProjection,
  point: Vec2,
  depth: number,
  verticalExaggeration: number,
): Position {
  if (mode === 'orbit') return centered(scene, point, depth, verticalExaggeration);
  const [lon, lat] = projection.toLonLat(point);
  return [lon, lat, 0];
}

function faceColor(surface: ProbeSurface, face: number, meanDepth: number, range: [number, number], options: RenderOptions): Rgba {
  const land = isLandFace(surface, face);
  if (options.confidenceMap && hasConfidence(surface)) {
    return land ? rgba(tokens.color.light.land, 255) : confidenceRgba(faceConfidence(surface, face), surface._FACE_EVIDENCE?.[face]);
  }
  const alpha = options.confidenceEncoding && !land ? 70 + Math.round(165 * faceConfidence(surface, face)) : 225;
  return surface.color ? rgba(surface.color, alpha) : depthRgba(meanDepth, range[0], range[1], alpha);
}

function faceLabel(surface: ProbeSurface, face: number, meanDepth: number): string {
  const depth = `${surface.name}: ${meanDepth.toFixed(1)} m`;
  const evidence = evidenceNames[surface._FACE_EVIDENCE?.[face] ?? -1];
  if (!hasConfidence(surface) || evidence === 'land') return depth;
  return `${depth}, confidence ${faceConfidence(surface, face).toFixed(2)}${evidence ? ` (${evidence})` : ''}`;
}

function surfaceTriangles(surface: ProbeSurface, scene: ProbeScene, options: RenderOptions): TriangleDatum[] {
  const range = sceneDepthRange(scene);
  return surface.triangles.map((triangle, face) => {
    const polygon = triangle.map((index) => {
      const xy = surface.vertices[index] ?? [0, 0];
      const depth = surface.z[index] ?? 0;
      return displayPosition(options.mode, scene, options.projection, xy, depth, options.verticalExaggeration);
    });
    const meanDepth = triangle.reduce((sum, index) => sum + (surface.z[index] ?? 0), 0) / triangle.length;
    return {
      polygon,
      fillColor: faceColor(surface, face, meanDepth, range, options),
      lineColor: [23, 40, 50, options.wireframe ? 90 : 0],
      label: faceLabel(surface, face, meanDepth),
    };
  });
}


function surfaceConfidenceHatches(surface: ProbeSurface, scene: ProbeScene, options: RenderOptions): LineDatum[] {
  if (!hasConfidence(surface) || (!options.confidenceEncoding && !options.confidenceMap)) return [];
  const out: LineDatum[] = [];
  for (const [face, triangle] of surface.triangles.entries()) {
    const confidence = faceConfidence(surface, face);
    const opacity = confidenceHatchOpacity(confidence, surface._FACE_EVIDENCE?.[face]);
    if (opacity <= 0 || isLandFace(surface, face)) continue;
    const [ia, ib, ic] = triangle;
    const a = surface.vertices[ia];
    const b = surface.vertices[ib];
    const c = surface.vertices[ic];
    const za = surface.z[ia];
    const zb = surface.z[ib];
    const zc = surface.z[ic];
    if (!a || !b || !c || za === undefined || zb === undefined || zc === undefined) continue;
    for (const fraction of [0.25, 0.5, 0.75]) {
      const p0: Vec2 = [a[0] + (b[0] - a[0]) * fraction, a[1] + (b[1] - a[1]) * fraction];
      const p1: Vec2 = [a[0] + (c[0] - a[0]) * fraction, a[1] + (c[1] - a[1]) * fraction];
      const z0 = za + (zb - za) * fraction;
      const z1 = za + (zc - za) * fraction;
      out.push({
        sourcePosition: displayPosition(options.mode, scene, options.projection, p0, z0, options.verticalExaggeration),
        targetPosition: displayPosition(options.mode, scene, options.projection, p1, z1, options.verticalExaggeration),
        color: rgba(tokens.color.light.hatch, Math.round(opacity * 255)),
        width: 0.8,
        label: `${surface.name}: confidence ${confidence.toFixed(2)}`,
      });
    }
  }
  return out;
}

function primitiveColor(primitive: ProbePrimitive, alpha = 235): Rgba {
  return rgba(primitive.color, alpha);
}

function primitivePosition(
  mode: RenderMode,
  scene: ProbeScene,
  projection: ChartProjection,
  point: Vec3,
  verticalExaggeration: number,
): Position {
  return displayPosition(mode, scene, projection, [point[0], point[1]], point[2], verticalExaggeration);
}

function lineData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): LineDatum[] {
  const out: LineDatum[] = [];
  for (const primitive of layer.prims) {
    for (let i = 0; i + 1 < primitive.pts.length; i += 2) {
      const a = primitive.pts[i];
      const b = primitive.pts[i + 1];
      if (!a || !b) continue;
      out.push({
        sourcePosition: primitivePosition(options.mode, scene, options.projection, a, options.verticalExaggeration),
        targetPosition: primitivePosition(options.mode, scene, options.projection, b, options.verticalExaggeration),
        color: primitiveColor(primitive),
        width: Math.max(1, primitive.size ?? 1),
        label: primitive.label || layer.name,
      });
    }
  }
  return out;
}

/** Joins the loose segments of an isobath into paths, so that a dash runs along the line and not per segment. */
export function stitchSegments(points: readonly Vec3[]): Vec3[][] {
  const key = (p: Vec3) => p.join(',');
  const segments: [Vec3, Vec3][] = [];
  for (let i = 0; i + 1 < points.length; i += 2) segments.push([points[i]!, points[i + 1]!]);
  const at = new Map<string, number[]>();
  segments.forEach((segment, i) => segment.forEach((p) => at.set(key(p), [...(at.get(key(p)) ?? []), i])));
  const used = new Set<number>();
  const extend = (path: Vec3[]): void => {
    for (;;) {
      const here = key(path[path.length - 1]!);
      const touching = at.get(here) ?? [];
      const next = touching.length === 2 ? touching.find((i) => !used.has(i)) : undefined;
      if (next === undefined) return;
      used.add(next);
      const [a, b] = segments[next]!;
      path.push(key(a) === here ? b : a);
    }
  };
  const paths: Vec3[][] = [];
  segments.forEach(([a, b], i) => {
    if (used.has(i)) return;
    used.add(i);
    const forward = [a, b];
    extend(forward);
    const back = [b, a];
    extend(back);
    paths.push([...back.slice(2).reverse(), ...forward]);
  });
  return paths;
}

function dashedData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): PathDatum[] {
  return layer.prims.flatMap((primitive) =>
    stitchSegments(primitive.pts).map((points) => ({
      path: points.map((point) => primitivePosition(options.mode, scene, options.projection, point, options.verticalExaggeration)),
      color: primitiveColor(primitive, 190),
      width: Math.max(1, primitive.size ?? 1),
      label: `${primitive.label || layer.name} (assumed)`,
    })),
  );
}

function pathData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): PathDatum[] {
  return layer.prims
    .filter((primitive) => primitive.pts.length >= 2)
    .map((primitive) => ({
      path: primitive.pts.map((point) => primitivePosition(options.mode, scene, options.projection, point, options.verticalExaggeration)),
      color: primitiveColor(primitive),
      width: Math.max(1, primitive.size ?? 1),
      label: primitive.label || layer.name,
    }));
}

function pointData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): PointDatum[] {
  return layer.prims.flatMap((primitive) =>
    primitive.pts.map((point) => ({
      position: primitivePosition(options.mode, scene, options.projection, point, options.verticalExaggeration),
      color: primitiveColor(primitive),
      radius: Math.max(2, primitive.size ?? 3),
      label: primitive.label || `${layer.name}: ${point[2].toFixed(1)} m`,
    })),
  );
}

function faceData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): TriangleDatum[] {
  const out: TriangleDatum[] = [];
  for (const primitive of layer.prims) {
    for (let i = 0; i + 2 < primitive.pts.length; i += 3) {
      const polygon = primitive.pts.slice(i, i + 3).map((point) =>
        primitivePosition(options.mode, scene, options.projection, point, options.verticalExaggeration),
      );
      if (polygon.length === 3) {
        out.push({
          polygon,
          fillColor: primitiveColor(primitive, 100),
          lineColor: primitiveColor(primitive, 170),
          label: primitive.label || layer.name,
        });
      }
    }
  }
  return out;
}

function textData(layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): PointDatum[] {
  return layer.prims
    .filter((primitive) => primitive.label && primitive.pts.length > 0)
    .map((primitive) => {
      const point = primitive.pts[0]!;
      return {
        position: primitivePosition(options.mode, scene, options.projection, point, options.verticalExaggeration),
        color: primitiveColor(primitive),
        radius: 1,
        label: primitive.label ?? '',
      };
    });
}

function pushPrimitiveLayer(layers: LayersList, layer: ProbeLayer, scene: ProbeScene, options: RenderOptions): void {
  const id = `${options.idPrefix}:${layer.name}`;
  const common = {
    pickable: true,
    coordinateSystem: options.mode === 'orbit' ? COORDINATE_SYSTEM.CARTESIAN : COORDINATE_SYSTEM.LNGLAT,
  };
  if (layer.kind === 'line' && isAssumedIsobathLayer(layer.name)) {
    layers.push(
      new PathLayer<PathDatum, { getDashArray: [number, number]; dashJustified: boolean }>({
        ...common,
        id,
        data: dashedData(layer, scene, options),
        getPath: (d) => d.path,
        getColor: (d) => d.color,
        getWidth: (d) => d.width,
        widthUnits: 'pixels',
        widthMinPixels: 1,
        extensions: [new PathStyleExtension({ dash: true, highPrecisionDash: true })],
        getDashArray: [5, 4],
        dashJustified: false,
      }),
    );
    return;
  }
  if (layer.kind === 'line' || layer.kind === 'arrow') {
    layers.push(
      new LineLayer<LineDatum>({
        ...common,
        id,
        data: lineData(layer, scene, options),
        getSourcePosition: (d) => d.sourcePosition,
        getTargetPosition: (d) => d.targetPosition,
        getColor: (d) => d.color,
        getWidth: (d) => d.width,
        widthUnits: 'pixels',
        widthMinPixels: 1,
      }),
    );
    return;
  }
  if (layer.kind === 'polyline') {
    layers.push(
      new PathLayer<PathDatum>({
        ...common,
        id,
        data: pathData(layer, scene, options),
        getPath: (d) => d.path,
        getColor: (d) => d.color,
        getWidth: (d) => d.width,
        widthUnits: 'pixels',
        widthMinPixels: 1,
      }),
    );
    return;
  }
  if (layer.kind === 'points') {
    layers.push(
      new ScatterplotLayer<PointDatum>({
        ...common,
        id,
        data: pointData(layer, scene, options),
        getPosition: (d) => d.position,
        getFillColor: (d) => d.color,
        getRadius: (d) => d.radius,
        radiusUnits: 'pixels',
        stroked: true,
        getLineColor: [23, 40, 50, 160],
        lineWidthMinPixels: 1,
      }),
    );
    return;
  }
  if (layer.kind === 'faces') {
    layers.push(
      new SolidPolygonLayer<TriangleDatum>({
        ...common,
        id,
        data: faceData(layer, scene, options),
        getPolygon: (d) => d.polygon,
        getFillColor: (d) => d.fillColor,
        getLineColor: (d) => d.lineColor,
        wireframe: true,
      }),
    );
    return;
  }
  if (layer.kind === 'label') {
    layers.push(
      new TextLayer<PointDatum>({
        ...common,
        id,
        data: textData(layer, scene, options),
        getPosition: (d) => d.position,
        getText: (d) => d.label,
        getColor: (d) => d.color,
        getSize: 12,
        sizeUnits: 'pixels',
        fontFamily: 'Noto Serif, Georgia, serif',
        characterSet: 'auto',
      }),
    );
  }
}


function sliceLayers(scene: ProbeScene, options: RenderOptions): LayersList {
  if (options.sliceLevel === null || options.sliceLevel === undefined) return [];
  const level = options.sliceLevel;
  const segments: LineDatum[] = [];
  const [zmin, zmax] = sceneDepthRange(scene);
  for (const surface of displaySurfaces(scene)) {
    if (options.visible[surface.name] === false) continue;
    const color = surface.color ? rgba(surface.color, 245) : depthRgba(level, zmin, zmax, 245);
    for (const triangle of surface.triangles) {
      const crossings: Vec2[] = [];
      for (let edge = 0; edge < 3; edge += 1) {
        const ia = triangle[edge]!;
        const ib = triangle[(edge + 1) % 3]!;
        const a = surface.vertices[ia];
        const b = surface.vertices[ib];
        const za = surface.z[ia];
        const zb = surface.z[ib];
        if (!a || !b || za === undefined || zb === undefined || za === zb) continue;
        if ((za < level && zb < level) || (za > level && zb > level)) continue;
        const t = Math.min(1, Math.max(0, (level - za) / (zb - za)));
        const point: Vec2 = [a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])];
        if (!crossings.some((other) => Math.hypot(other[0] - point[0], other[1] - point[1]) < 1e-7)) crossings.push(point);
      }
      if (crossings.length >= 2) {
        const a = crossings[0]!;
        const b = crossings[1]!;
        segments.push({
          sourcePosition: displayPosition(options.mode, scene, options.projection, a, level, options.verticalExaggeration),
          targetPosition: displayPosition(options.mode, scene, options.projection, b, level, options.verticalExaggeration),
          color,
          width: 1.6,
          label: `${surface.name} slice ${level.toFixed(2)} m`,
        });
      }
    }
  }
  if (!segments.length) return [];
  return [
    new LineLayer<LineDatum>({
      id: `${options.idPrefix}:depth-slice`,
      data: segments,
      getSourcePosition: (d) => d.sourcePosition,
      getTargetPosition: (d) => d.targetPosition,
      getColor: (d) => d.color,
      getWidth: (d) => d.width,
      widthUnits: 'pixels',
      widthMinPixels: 1,
      pickable: true,
      coordinateSystem: options.mode === 'orbit' ? COORDINATE_SYSTEM.CARTESIAN : COORDINATE_SYSTEM.LNGLAT,
    }),
  ];
}

function sectionLayers(scene: ProbeScene, options: RenderOptions): LayersList {
  if (!options.section) return [];
  const { a, b } = options.section;
  const path = [a, b].map((point) => displayPosition(options.mode, scene, options.projection, point, 0, options.verticalExaggeration));
  const points = [a, b].map((point) => ({
    position: displayPosition(options.mode, scene, options.projection, point, 0, options.verticalExaggeration),
    color: [154, 104, 30, 255] as Rgba,
    radius: 5,
    label: 'section endpoint',
  }));
  const coordinateSystem = options.mode === 'orbit' ? COORDINATE_SYSTEM.CARTESIAN : COORDINATE_SYSTEM.LNGLAT;
  return [
    new PathLayer({
      id: `${options.idPrefix}:section-line`,
      data: [{ path }],
      getPath: (d: { path: Position[] }) => d.path,
      getColor: [154, 104, 30, 255],
      getWidth: 3,
      widthUnits: 'pixels',
      coordinateSystem,
    }),
    new ScatterplotLayer<PointDatum>({
      id: `${options.idPrefix}:section-points`,
      data: points,
      getPosition: (d) => d.position,
      getFillColor: (d) => d.color,
      getRadius: (d) => d.radius,
      radiusUnits: 'pixels',
      coordinateSystem,
    }),
  ];
}

export function buildDeckLayers(scene: ProbeScene, options: RenderOptions): LayersList {
  const layers: LayersList = [];
  for (const surface of displaySurfaces(scene)) {
    if (options.visible[surface.name] === false) continue;
    layers.push(
      new SolidPolygonLayer<TriangleDatum>({
        id: `${options.idPrefix}:surface:${surface.name}`,
        data: surfaceTriangles(surface, scene, options),
        getPolygon: (d) => d.polygon,
        getFillColor: (d) => d.fillColor,
        getLineColor: (d) => d.lineColor,
        wireframe: options.wireframe,
        filled: true,
        extruded: false,
        pickable: true,
        autoHighlight: true,
        coordinateSystem: options.mode === 'orbit' ? COORDINATE_SYSTEM.CARTESIAN : COORDINATE_SYSTEM.LNGLAT,
      }),
    );
    const hatches = surfaceConfidenceHatches(surface, scene, options);
    if (hatches.length) {
      layers.push(
        new LineLayer<LineDatum>({
          id: `${options.idPrefix}:surface-confidence:${surface.name}`,
          data: hatches,
          getSourcePosition: (d) => d.sourcePosition,
          getTargetPosition: (d) => d.targetPosition,
          getColor: (d) => d.color,
          getWidth: (d) => d.width,
          widthUnits: 'pixels',
          widthMinPixels: 0.5,
          pickable: false,
          coordinateSystem: options.mode === 'orbit' ? COORDINATE_SYSTEM.CARTESIAN : COORDINATE_SYSTEM.LNGLAT,
        }),
      );
    }
  }
  for (const layer of scene.layers ?? []) {
    if (options.visible[layer.name] === false) continue;
    pushPrimitiveLayer(layers, layer, scene, options);
  }
  layers.push(...sliceLayers(scene, options));
  layers.push(...sectionLayers(scene, options));
  return layers;
}

export interface CatalogEntry {
  name: string;
  group: string;
  label: string;
  color: string;
  kind: 'surface' | ProbeLayer['kind'];
  stage?: string | undefined;
}

export function buildCatalog(scene: ProbeScene): CatalogEntry[] {
  const entries: CatalogEntry[] = [];
  for (const surface of displaySurfaces(scene)) {
    const [group, label] = layerGroup(surface.name);
    entries.push({ name: surface.name, group, label, color: surface.color ?? '#16778e', kind: 'surface', stage: surface.stage });
  }
  for (const layer of scene.layers ?? []) {
    const [group, label] = layerGroup(layer.name);
    entries.push({
      name: layer.name,
      group,
      label,
      color: layer.prims[0]?.color ?? '#40545d',
      kind: layer.kind,
      stage: layer.stage,
    });
  }
  return entries;
}
