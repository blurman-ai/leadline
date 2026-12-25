import { describe, expect, it } from 'vitest';

import { encodeGlbSurface, isobathsGeoJson } from '../src/exporters';
import { methodFromLink, surfaceMethods } from '../src/methods';
import { contourCrossings, interpolateSurface, sampleSurfaceLine } from '../src/section';
import { buildDeckLayers, stitchSegments } from '../src/rendering';
import { confidenceRgba, gridToSurface, makeChartProjection } from '../src/scene';
import type { ProbeScene, ProbeSurface } from '../src/types';
import { readWorkspaceHash, writeWorkspaceHash } from '../src/url-state';

const surface: ProbeSurface = {
  name: 'surface/test',
  vertices: [
    [0, 0],
    [100, 0],
    [0, 100],
  ],
  triangles: [[0, 1, 2]],
  z: [10, 20, 30],
  _CONFIDENCE: [1, 0.5, 0],
};

describe('section sampling', () => {
  it('interpolates depth and confidence inside a triangle', () => {
    const hit = interpolateSurface(surface, 25, 25);
    expect(hit?.depth).toBeCloseTo(17.5);
    expect(hit?.confidence).toBeCloseTo(0.625);
  });

  it('samples null outside the surface', () => {
    const rows = sampleSurfaceLine(surface, { a: [0, 0], b: [150, 0] }, 4);
    expect(rows[0]?.depth).toBeCloseTo(10);
    expect(rows[3]?.depth).toBeNull();
  });

  it('finds source contour crossings in chart coordinates', () => {
    const scene: ProbeScene = {
      bbox: [0, 0, 100, 100, 0, 20],
      layers: [
        {
          name: 'map/contours',
          kind: 'line',
          prims: [{ pts: [[50, -10, 12], [50, 110, 12]], color: '#000' }],
        },
      ],
    };
    const rows = contourCrossings(scene, { a: [0, 50], b: [100, 50] }, {});
    expect(rows).toEqual([{ s: 50, level: 12 }]);
  });
});

describe('grid transport conversion', () => {
  it('converts a regular grid only for display', () => {
    const mesh = gridToSurface({ name: 'truth', nx: 2, ny: 2, x0: 10, y0: 20, dx: 5, dy: 6, z: [1, 2, 3, 4] });
    expect(mesh.vertices).toHaveLength(4);
    expect(mesh.triangles).toHaveLength(2);
    expect(mesh.vertices[3]).toEqual([15, 26]);
  });
});

describe('local chart projection', () => {
  it('round-trips chart metres through the display-only pseudo-geographic transform', () => {
    const projection = makeChartProjection({ bbox: [100, 200, 300, 400, 0, 10] });
    const lonlat = projection.toLonLat([250, 350]);
    const xy = projection.fromLonLat(lonlat);
    expect(xy[0]).toBeCloseTo(250);
    expect(xy[1]).toBeCloseTo(350);
  });
});

describe('GLB export', () => {
  it('writes a deterministic binary glTF envelope with aligned chunks', () => {
    const bytes = encodeGlbSurface(surface, { method: 'canonical', params_hash: 'abc', git_describe: 'test' });
    const view = new DataView(bytes);
    expect(view.getUint32(0, true)).toBe(0x46546c67);
    expect(view.getUint32(4, true)).toBe(2);
    expect(view.getUint32(8, true)).toBe(bytes.byteLength);
    expect(view.getUint32(12, true) % 4).toBe(0);
    const binHeader = 20 + view.getUint32(12, true);
    expect(view.getUint32(binHeader + 4, true)).toBe(0x004e4942);
    expect(bytes.byteLength).toBe(binHeader + 8 + view.getUint32(binHeader, true));
    const again = encodeGlbSurface(surface, { method: 'canonical', params_hash: 'abc', git_describe: 'test' });
    expect(new Uint8Array(bytes)).toEqual(new Uint8Array(again));
  });
});

describe('GeoJSON export', () => {
  it('exports synthetic isobath segments in chart-local metres with the caveat', () => {
    const scene: ProbeScene = {
      bbox: [0, 0, 10, 10, 0, 10],
      provenance: { method: 'canonical', params_hash: 'abc', git_describe: 'test' },
      layers: [
        {
          name: 'synthetic/isobaths',
          kind: 'line',
          prims: [{ pts: [[1, 2, 12], [3, 4, 12]], color: '#38bdf8' }],
        },
      ],
    };
    const parsed = JSON.parse(isobathsGeoJson(scene));
    expect(parsed.caveat).toMatch('never authoritative');
    expect(parsed.features).toHaveLength(1);
    expect(parsed.features[0].properties.level).toBe(12);
    expect(parsed.features[0].geometry.coordinates).toEqual([
      [1, 2],
      [3, 4],
    ]);
  });
});


describe('surface rendering parity helpers', () => {
  it('adds confidence hatching and a depth-slice layer for uncertain surfaces', () => {
    const scene: ProbeScene = { bbox: [0, 0, 100, 100, 0, 30], surfaces: [surface] };
    const layers = buildDeckLayers(scene, {
      mode: 'plan',
      projection: makeChartProjection(scene),
      visible: {},
      wireframe: false,
      confidenceEncoding: true,
      verticalExaggeration: 8,
      sliceLevel: 20,
      idPrefix: 'test',
    });
    const ids = layers.map((layer) => String((layer as { id?: string }).id));
    expect(ids).toContain('test:surface:surface/test');
    expect(ids).toContain('test:surface-confidence:surface/test');
    expect(ids).toContain('test:depth-slice');
  });
});

describe('confidence map', () => {
  const scene: ProbeScene = {
    bbox: [0, 0, 100, 100, 0, 30],
    surfaces: [
      {
        ...surface,
        vertices: [...surface.vertices, [100, 100], [200, 100]],
        triangles: [[0, 1, 2], [1, 3, 2], [1, 4, 3]],
        z: [10, 20, 30, 5, 5],
        _CONFIDENCE: [0.9, 0.9, 0.9, 0.9, 0.9],
        _EVIDENCE: [0, 0, 0, 0, 0],
        _FACE_CONFIDENCE: [0.1, 0.9, 1],
        _FACE_EVIDENCE: [0, 2, 3],
      },
    ],
    layers: [
      { name: 'synthetic/live', kind: 'line', prims: [{ pts: [[0, 0, 5], [1, 0, 5]] }] },
      { name: 'synthetic/assumed', kind: 'line', prims: [{ pts: [[0, 0, 5], [1, 0, 5], [2, 0, 5], [1, 0, 5]] }] },
    ],
  };
  const options = {
    mode: 'plan' as const,
    projection: makeChartProjection(scene),
    visible: {},
    wireframe: false,
    confidenceEncoding: false,
    confidenceMap: true,
    verticalExaggeration: 8,
    idPrefix: 'test',
  };
  const layerData = (id: string, over = {}): Record<string, unknown>[] => {
    const layer = buildDeckLayers(scene, { ...options, ...over }).find((item) => (item as { id?: string }).id === id);
    return ((layer as { props?: { data?: Record<string, unknown>[] } } | undefined)?.props?.data ?? []) as Record<string, unknown>[];
  };

  it('colours each face by its own value, not by its corners, and leaves land out of the scale', () => {
    const faces = layerData('test:surface:surface/test');
    expect(faces[0]?.fillColor).toEqual(confidenceRgba(0.1));
    expect(faces[1]?.fillColor).toEqual(confidenceRgba(0.9));
    expect(faces[2]?.fillColor).toEqual([229, 220, 195, 255]);
    expect(String(faces[0]?.label)).toContain('confidence 0.10 (assumed)');
  });

  it('hatches low faces only', () => {
    const hatches = layerData('test:surface-confidence:surface/test');
    expect(hatches).toHaveLength(3);
    expect(hatches.every((hatch) => String(hatch.label).endsWith('0.10'))).toBe(true);
  });

  it('keeps the depth colours when switched off', () => {
    const faces = layerData('test:surface:surface/test', { confidenceMap: false });
    expect(faces[0]?.fillColor).not.toEqual(confidenceRgba(0.1));
  });

  it('draws assumed isobaths as one dashed path and says so in the export', () => {
    const dashed = buildDeckLayers(scene, options).find((item) => (item as { id?: string }).id === 'test:synthetic/assumed');
    const props = (dashed as unknown as { props: { getDashArray: number[]; data: { path: unknown[] }[] } }).props;
    expect(props.getDashArray).toEqual([5, 4]);
    expect(props.data).toHaveLength(1);
    expect(props.data[0]?.path).toHaveLength(3);
    const exported = JSON.parse(isobathsGeoJson(scene)) as { features: { properties: { assumed: boolean } }[] };
    expect(exported.features.map((f) => f.properties.assumed)).toEqual([false, true, true]);
  });

  it('stitches closed rings and stops at forks', () => {
    const ring = stitchSegments([[0, 0, 1], [1, 0, 1], [1, 0, 1], [1, 1, 1], [1, 1, 1], [0, 0, 1]]);
    expect(ring).toHaveLength(1);
    expect(ring[0]).toHaveLength(4);
    const fork = stitchSegments([[0, 0, 1], [1, 0, 1], [1, 0, 1], [2, 0, 1], [1, 0, 1], [1, 1, 1]]);
    expect(fork).toHaveLength(3);
  });

  it('carries the evidence class into the GLB', () => {
    const bytes = encodeGlbSurface(scene.surfaces![0]!);
    const length = new DataView(bytes).getUint32(12, true);
    const gltf = JSON.parse(new TextDecoder().decode(new Uint8Array(bytes, 20, length))) as {
      meshes: { primitives: { attributes: Record<string, number> }[] }[];
    };
    expect(gltf.meshes[0]?.primitives[0]?.attributes).toHaveProperty('_EVIDENCE');
  });
});

describe('share URL state', () => {
  it('round-trips recipe, run, compare and section state', () => {
    const a = 'a'.repeat(64);
    const b = 'b'.repeat(64);
    const hash = writeWorkspaceHash({
      presetId: 'us5ny1cm',
      method: 'canonical',
      params: { interval: 2, adaptive: true },
      runId: a,
      compareA: a,
      compareB: b,
      swipe: 0.7,
      section: true,
    });
    expect(readWorkspaceHash(hash)).toEqual({
      presetId: 'us5ny1cm',
      method: 'canonical',
      params: { interval: 2, adaptive: true },
      runId: a,
      compareA: a,
      compareB: b,
      swipe: 0.7,
      section: true,
    });
  });

  it('opens an old link with the method it names', () => {
    const old = '#preset=us5ny1cm&method=canonical';
    expect(methodFromLink(readWorkspaceHash(old).method)).toBe('canonical');
  });
});

describe('surface method', () => {
  it('starts with the product surface and offers the others', () => {
    expect(methodFromLink(readWorkspaceHash('').method)).toBe('tension');
    expect([...surfaceMethods].sort()).toEqual(['canonical', 'naive', 'strip', 'tension']);
  });
});
