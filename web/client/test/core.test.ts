import { describe, expect, it } from 'vitest';

import { encodeGlbSurface, isobathsGeoJson } from '../src/exporters';
import { methodFromLink, surfaceMethods } from '../src/methods';
import { contourCrossings, interpolateSurface, sampleSurfaceLine } from '../src/section';
import { buildDeckLayers, stitchSegments, type SurfaceAccessors } from '../src/rendering';
import { gridToSurface, makeChartProjection, sceneFocusBounds, supportMesh, type SurfacePart } from '../src/scene';
import { noSupport, SupportExtension } from '../src/support-extension';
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
  _SUPPORT: [1, 0.5, 0],
};

describe('section sampling', () => {
  it('interpolates depth and support inside a triangle', () => {
    const hit = interpolateSurface(surface, 25, 25);
    expect(hit?.depth).toBeCloseTo(17.5);
    expect(hit?.support).toBeCloseTo(0.625);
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
  it('adds a depth-slice layer', () => {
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
        _SUPPORT: [1, 0.6, 0.3, 0.1, 0],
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

  type Face = { polygon: [number, number][]; support: number[]; hatch: number; fillColor: number[]; label: string };
  const faces = (over = {}): Face[] => {
    const layer = buildDeckLayers(scene, { ...options, ...over })[0] as unknown as { props: SurfaceAccessors & { data: SurfacePart[] } };
    const { data, getPolygon, getFillColor, getSupport, getHatch, describe: label } = layer.props;
    return data.map((part) => ({ polygon: getPolygon(part) as [number, number][], support: getSupport(part), hatch: getHatch(part), fillColor: getFillColor(part), label: label(part) }));
  };

  it('gives every vertex its support, the same in faces of different classes, and leaves land out of the scale', () => {
    const [assumed, measured, land] = faces();
    const at = (face: Face) => new Map(face.polygon.map((p, i) => [p.slice(0, 2).join(), face.support[i]]));
    const [left, right] = [at(assumed!), at(measured!)];
    const common = [...left.keys()].filter((p) => right.has(p));
    expect(common).toHaveLength(2);
    common.forEach((p) => expect(right.get(p)).toBe(left.get(p)));
    expect([...left.values()].sort()).toEqual([0.3, 0.6, 1]);
    expect(land!.support).toEqual([noSupport, noSupport, noSupport, noSupport]);
    expect(land!.fillColor).toEqual([229, 220, 195, 255]);
    expect(assumed!.fillColor[3]).toBe(255); // else the paper shines through and no colour is that of the legend
    expect(assumed!.label).toContain('confidence 0.10 (assumed)');
  });

  it('hands polygons over closed and clockwise, as deck.gl keeps them, so that values stay with their vertices', () => {
    for (const { polygon: ring, support } of faces()) {
      expect(ring).toHaveLength(4);
      expect(support).toHaveLength(4);
      expect(ring[3]).toEqual(ring[0]);
      const [a, b, c] = ring as [[number, number], [number, number], [number, number]];
      expect((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])).toBeLessThan(0);
    }
  });

  it('uses the support for the transparency too and keeps the hatching of a run without it', () => {
    const extensions = (over: object, from = scene) => {
      const layer = buildDeckLayers(from, { ...options, ...over })[0] as unknown as { props: { extensions: SupportExtension[] } };
      return layer.props.extensions.map((extension) => extension.opts.use);
    };
    expect(extensions({})).toEqual(['colour']);
    expect(extensions({ confidenceMap: false, confidenceEncoding: true })).toEqual(['opacity']);
    expect(extensions({ confidenceMap: false })).toEqual([]);
    const old: ProbeScene = { ...scene, surfaces: [{ ...scene.surfaces![0]!, _SUPPORT: undefined }] };
    expect(extensions({}, old)).toEqual(['hatch only']);
  });

  it('cuts both faces of an edge at the same midpoints and keeps the shape', () => {
    const cut = supportMesh({
      ...surface,
      vertices: [[0, 0], [100, 0], [0, 100], [100, 100]],
      triangles: [[0, 1, 2], [1, 3, 2]],
      z: [10, 20, 30, 40],
      _SUPPORT: [1, 1, 1, 1],
      _SUPPORT_MIDPOINTS: [[1, 2, 0.2], [1, 4, 0.5]],
    });
    expect(cut.vertices.slice(4)).toEqual([[50, 50], [75, 25]]);
    expect(cut.z.slice(4)).toEqual([25, 22.5]);
    expect(cut.support.slice(4)).toEqual([0.2, 0.5]);
    expect(cut.parts.map((part) => part.face)).toEqual([0, 0, 0, 1, 1, 1]);
    const area = cut.parts.reduce((sum, { corners }) => {
      const [a, b, c] = corners.map((i) => cut.vertices[i]!) as [[number, number], [number, number], [number, number]];
      return sum + Math.abs((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])) / 2;
    }, 0);
    expect(area).toBeCloseTo(10000);
    const uses = new Map<string, number>();
    for (const { corners } of cut.parts)
      corners.forEach((a, k) => {
        const edge = [a, corners[(k + 1) % 3]!].sort((x, y) => x - y).join();
        uses.set(edge, (uses.get(edge) ?? 0) + 1);
      });
    expect([...uses.values()].filter((n) => n === 1)).toHaveLength(4); // the outline only: the parts fit together
  });

  it('hatches assumed faces only', () => {
    const [assumed, measured, land] = faces();
    expect(assumed!.hatch).toBeGreaterThan(0);
    expect([measured!.hatch, land!.hatch]).toEqual([0, 0]);
  });

  it('keeps the depth colours when switched off', () => {
    const land = [229, 220, 195, 255];
    const [assumed, measured, shore] = faces({ confidenceMap: false });
    expect(assumed!.fillColor).not.toEqual(measured!.fillColor);
    expect(shore!.fillColor).not.toEqual(land);
  });

  it('goes through the vertices for the bounds of the scene once, not at every vertex of the 3D view', () => {
    let reads = 0;
    const counted: ProbeScene = { ...scene, get surfaces() { reads += 1; return scene.surfaces!; } };
    sceneFocusBounds(counted);
    const once = reads;
    for (let i = 0; i < 5; i += 1) sceneFocusBounds(counted);
    expect(reads).toBe(once);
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

// What the browser saves is read back and compared with the scene value by value (#257).
describe('confidence round trip', () => {
  const quad: ProbeSurface = {
    name: 'surface/quad',
    vertices: [
      [0, 0],
      [100, 0],
      [0, 100],
      [100, 100],
    ],
    triangles: [
      [0, 1, 2],
      [1, 3, 2],
    ],
    z: [10, 20, 30, 40],
    _CONFIDENCE: [1, 0.5, 0.25, 0.001],
    _EVIDENCE: [2, 1, 0, 3],
    _SUPPORT: [1, 0.625, 0.125, 0],
    _FACE_CONFIDENCE: [0.75, 0.125],
    _FACE_EVIDENCE: [1, 0],
  };

  function readGlb(glb: ArrayBuffer) {
    const view = new DataView(glb);
    const jsonLength = view.getUint32(12, true);
    const json = JSON.parse(new TextDecoder().decode(new Uint8Array(glb, 20, jsonLength)));
    const binStart = 20 + jsonLength + 8;
    expect(view.getUint32(8, true)).toBe(glb.byteLength);
    expect(json.buffers[0].byteLength).toBe(glb.byteLength - binStart);
    const read = (index: number): number[] => {
      const accessor = json.accessors[index];
      const span = json.bufferViews[accessor.bufferView];
      const count = accessor.count * (accessor.type === 'VEC3' ? 3 : 1);
      expect(span.byteOffset % 4).toBe(0);
      expect(span.byteLength).toBe(count * 4);
      expect(span.byteOffset + span.byteLength).toBeLessThanOrEqual(json.buffers[0].byteLength);
      return Array.from({ length: count }, (_, i) =>
        accessor.componentType === 5126
          ? view.getFloat32(binStart + span.byteOffset + 4 * i, true)
          : view.getUint32(binStart + span.byteOffset + 4 * i, true),
      );
    };
    return { primitive: json.meshes[0].primitives[0], read };
  }

  it('GLB gives back every vertex and face value with its class', () => {
    const { primitive, read } = readGlb(encodeGlbSurface(quad));
    const close = (got: number[], want: number[]) => {
      expect(got).toHaveLength(want.length);
      got.forEach((value, i) => expect(value).toBeCloseTo(want[i]!, 6));
    };
    close(read(primitive.attributes._DEPTH), quad.z);
    close(read(primitive.attributes._CONFIDENCE), quad._CONFIDENCE!);
    close(read(primitive.attributes._EVIDENCE), quad._EVIDENCE!);
    close(read(primitive.attributes._SUPPORT), quad._SUPPORT!);
    close(read(primitive.extras.faceConfidence), quad._FACE_CONFIDENCE!);
    close(read(primitive.extras.faceEvidence), quad._FACE_EVIDENCE!);
    expect(read(primitive.indices)).toEqual(quad.triangles.flat());
    expect(primitive.extras.evidenceClasses).toEqual(['assumed', 'bounded', 'measured', 'land']);
  });

  it('GLB leaves the classes out when the run has none', () => {
    const { primitive, read } = readGlb(encodeGlbSurface(surface));
    expect(read(primitive.attributes._SUPPORT)).toEqual([1, 0.5, 0]);
    expect(primitive.attributes._EVIDENCE).toBeUndefined();
    expect(primitive.extras).toBeUndefined();
    expect(read(primitive.attributes._CONFIDENCE)).toEqual([1, 0.5, 0]);
  });

  it('GeoJSON gives back the values of each segment', () => {
    const scene: ProbeScene = {
      bbox: [0, 0, 100, 100, 0, 20],
      layers: [
        {
          name: 'synthetic/isobaths',
          kind: 'line',
          prims: [
            {
              pts: [[0, 0, 5], [10, 0, 5], [10, 0, 5], [20, 0, 5]],
              color: '#000',
              _CONFIDENCE: [0.75, 0.5],
              _MIN_CONFIDENCE: [0.625, 0.25],
              _EVIDENCE: [2, 1],
            },
          ],
        },
        {
          name: 'synthetic/assumed',
          kind: 'line',
          prims: [{ pts: [[0, 50, 6], [10, 50, 6]], color: '#000', _CONFIDENCE: [0.125], _MIN_CONFIDENCE: [0.0625], _EVIDENCE: [0] }],
        },
      ],
    };
    const back = JSON.parse(isobathsGeoJson(scene)).features.map(
      (f: { geometry: { coordinates: number[][] }; properties: Record<string, unknown> }) => [
        f.geometry.coordinates[0]![0],
        f.properties.level,
        f.properties.assumed,
        f.properties.mean_confidence,
        f.properties.min_confidence,
        f.properties.evidence,
      ],
    );
    expect(back).toEqual([
      [0, 5, false, 0.75, 0.625, 'measured'],
      [10, 5, false, 0.5, 0.25, 'bounded'],
      [0, 6, true, 0.125, 0.0625, 'assumed'],
    ]);
  });
});
