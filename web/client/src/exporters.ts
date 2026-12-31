import { evidenceNames, isAssumedIsobathLayer, isSyntheticIsobathLayer, surfaceConfidence } from './scene';
import type { ProbePrimitive, ProbeScene, ProbeSurface, SceneProvenance } from './types';

export const advisoryCaveat =
  'Advisory reconstruction for simulation and appraisal — never authoritative navigation depth.';

interface GeoJsonLineFeature {
  type: 'Feature';
  properties: Record<string, number | string | boolean>;
  geometry: { type: 'LineString'; coordinates: [number, number][] };
}

function align4(length: number): number {
  return (length + 3) & ~3;
}

function appendPadded(target: Uint8Array, source: ArrayBuffer, offset: number): number {
  const bytes = new Uint8Array(source);
  target.set(bytes, offset);
  return offset + align4(bytes.byteLength);
}

function jsonBytes(value: unknown): Uint8Array {
  return new TextEncoder().encode(JSON.stringify(value));
}

export function encodeGlbSurface(surface: ProbeSurface, provenance?: SceneProvenance): ArrayBuffer {
  const vertexCount = surface.vertices.length;
  if (surface.z.length !== vertexCount) throw new Error('surface z is not aligned with vertices');
  for (const tri of surface.triangles) {
    if (tri.some((index) => index < 0 || index >= vertexCount)) throw new Error('surface triangle index out of range');
  }

  const positions = new Float32Array(vertexCount * 3);
  const depths = new Float32Array(vertexCount);
  const confidence = new Float32Array(vertexCount);
  const min = [Infinity, Infinity, Infinity];
  const max = [-Infinity, -Infinity, -Infinity];
  for (let i = 0; i < vertexCount; i += 1) {
    const xy = surface.vertices[i];
    const depth = surface.z[i];
    if (!xy || depth === undefined || !Number.isFinite(depth)) throw new Error('surface contains a missing or non-finite vertex');
    const p = [xy[0], -depth, -xy[1]];
    positions.set(p, i * 3);
    depths[i] = depth;
    confidence[i] = surfaceConfidence(surface, i);
    for (let k = 0; k < 3; k += 1) {
      const component = p[k] ?? 0;
      min[k] = Math.min(min[k] ?? component, component);
      max[k] = Math.max(max[k] ?? component, component);
    }
  }
  const evidence = surface._EVIDENCE?.length === vertexCount ? new Float32Array(surface._EVIDENCE) : null;
  const support = surface._SUPPORT?.length === vertexCount ? new Float32Array(surface._SUPPORT) : null;
  const faces = surface.triangles.length;
  const perFace = (values: number[] | undefined): Float32Array<ArrayBuffer> | null => (evidence && values?.length === faces ? new Float32Array(values) : null);
  const faceConfidence = perFace(surface._FACE_CONFIDENCE);
  const faceEvidence = perFace(surface._FACE_EVIDENCE);
  const indices = new Uint32Array(faces * 3);
  surface.triangles.forEach((tri, i) => indices.set(tri, i * 3));

  const binLength = align4(positions.byteLength) + align4(depths.byteLength) + align4(confidence.byteLength) + align4(indices.byteLength) + (evidence?.byteLength ?? 0) + (faceConfidence?.byteLength ?? 0) + (faceEvidence?.byteLength ?? 0) + (support?.byteLength ?? 0);
  const bin = new Uint8Array(binLength);
  const posOffset = appendPadded(bin, positions.buffer, 0);
  const depthOffset = appendPadded(bin, depths.buffer, posOffset);
  const confOffset = appendPadded(bin, confidence.buffer, depthOffset);
  const indexOffset = appendPadded(bin, indices.buffer, confOffset);
  const evidenceOffset = evidence ? appendPadded(bin, evidence.buffer, indexOffset) : indexOffset;
  const faceOffset = faceConfidence ? appendPadded(bin, faceConfidence.buffer, evidenceOffset) : evidenceOffset;
  const supportOffset = faceEvidence ? appendPadded(bin, faceEvidence.buffer, faceOffset) : faceOffset;
  if (support) appendPadded(bin, support.buffer, supportOffset);

  const bufferViews: { buffer: number; byteOffset: number; byteLength: number; target?: number }[] = [
    { buffer: 0, byteOffset: 0, byteLength: positions.byteLength, target: 34962 },
    { buffer: 0, byteOffset: posOffset, byteLength: depths.byteLength, target: 34962 },
    { buffer: 0, byteOffset: depthOffset, byteLength: confidence.byteLength, target: 34962 },
    { buffer: 0, byteOffset: confOffset, byteLength: indices.byteLength, target: 34963 },
  ];
  const accessors: { bufferView: number; componentType: number; count: number; type: string; min?: number[]; max?: number[] }[] = [
    { bufferView: 0, componentType: 5126, count: vertexCount, type: 'VEC3', min, max },
    { bufferView: 1, componentType: 5126, count: vertexCount, type: 'SCALAR' },
    { bufferView: 2, componentType: 5126, count: vertexCount, type: 'SCALAR' },
    { bufferView: 3, componentType: 5125, count: indices.length, type: 'SCALAR' },
  ];
  const attributes: Record<string, number> = { POSITION: 0, _DEPTH: 1, _CONFIDENCE: 2 };
  if (evidence) {
    attributes._EVIDENCE = 4;
    bufferViews.push({ buffer: 0, byteOffset: indexOffset, byteLength: evidence.byteLength, target: 34962 });
    accessors.push({ bufferView: 4, componentType: 5126, count: vertexCount, type: 'SCALAR' });
  }
  // glTF has no attribute per triangle: as in the GLB of `leadline export`, extras name the two accessors.
  let extras: Record<string, unknown> | undefined;
  if (faceConfidence && faceEvidence) {
    bufferViews.push({ buffer: 0, byteOffset: evidenceOffset, byteLength: faceConfidence.byteLength });
    bufferViews.push({ buffer: 0, byteOffset: faceOffset, byteLength: faceEvidence.byteLength });
    accessors.push({ bufferView: 5, componentType: 5126, count: faces, type: 'SCALAR' });
    accessors.push({ bufferView: 6, componentType: 5126, count: faces, type: 'SCALAR' });
    extras = { faceConfidence: 5, faceEvidence: 6, evidenceClasses: [...evidenceNames] };
  }
  if (support) {
    attributes._SUPPORT = accessors.length;
    accessors.push({ bufferView: bufferViews.length, componentType: 5126, count: vertexCount, type: 'SCALAR' });
    bufferViews.push({ buffer: 0, byteOffset: supportOffset, byteLength: support.byteLength, target: 34962 });
  }
  const gltf = {
    asset: {
      version: '2.0',
      generator: 'leadline-web-client',
      extras: {
        caveat: advisoryCaveat,
        coordinateSpace: 'chart-local-metres; POSITION=(east,-depth,-north)',
        method: provenance?.method ?? 'unknown',
        paramsHash: provenance?.params_hash ?? 'unknown',
      },
    },
    scene: 0,
    scenes: [{ nodes: [0] }],
    nodes: [{ mesh: 0, name: surface.name }],
    meshes: [
      {
        name: surface.name,
        primitives: [{ attributes, indices: 3, mode: 4, ...(extras ? { extras } : {}) }],
      },
    ],
    buffers: [{ byteLength: binLength }],
    bufferViews,
    accessors,
  };

  const json = jsonBytes(gltf);
  const jsonLength = align4(json.byteLength);
  const totalLength = 12 + 8 + jsonLength + 8 + binLength;
  const out = new ArrayBuffer(totalLength);
  const bytes = new Uint8Array(out);
  const view = new DataView(out);
  view.setUint32(0, 0x46546c67, true);
  view.setUint32(4, 2, true);
  view.setUint32(8, totalLength, true);
  view.setUint32(12, jsonLength, true);
  view.setUint32(16, 0x4e4f534a, true);
  bytes.set(json, 20);
  for (let i = json.byteLength; i < jsonLength; i += 1) bytes[20 + i] = 0x20;
  const binHeader = 20 + jsonLength;
  view.setUint32(binHeader, binLength, true);
  view.setUint32(binHeader + 4, 0x004e4942, true);
  bytes.set(bin, binHeader + 8);
  return out;
}

// Names as in the GeoJSON of `leadline export`.
function segmentConfidence(prim: ProbePrimitive, index: number): { mean_confidence?: number; min_confidence?: number; evidence?: string } {
  const mean = prim._CONFIDENCE?.[index];
  const min = prim._MIN_CONFIDENCE?.[index];
  const evidence = evidenceNames[prim._EVIDENCE?.[index] ?? -1];
  return mean === undefined || min === undefined || !evidence ? {} : { mean_confidence: mean, min_confidence: min, evidence };
}

export function isobathsGeoJson(scene: ProbeScene): string {
  const features: GeoJsonLineFeature[] = [];
  for (const layer of scene.layers ?? []) {
    if (!isSyntheticIsobathLayer(layer.name) || layer.kind !== 'line') continue;
    let featureIndex = 0;
    for (const prim of layer.prims) {
      for (let i = 0; i + 1 < prim.pts.length; i += 2) {
        const a = prim.pts[i];
        const b = prim.pts[i + 1];
        if (!a || !b) continue;
        features.push({
          type: 'Feature',
          properties: {
            level: (a[2] + b[2]) / 2,
            synthetic: true,
            assumed: isAssumedIsobathLayer(layer.name),
            ...segmentConfidence(prim, i / 2),
            coordinateSpace: 'chart-local-metres',
            method: scene.provenance?.method ?? 'unknown',
            paramsHash: scene.provenance?.params_hash ?? 'unknown',
          },
          geometry: {
            type: 'LineString',
            coordinates: [
              [a[0], a[1]],
              [b[0], b[1]],
            ],
          },
        });
        featureIndex += 1;
      }
    }
  }
  return `${JSON.stringify(
    {
      type: 'FeatureCollection',
      caveat: advisoryCaveat,
      coordinateSpace: 'chart-local-metres',
      generatedBy: 'leadline-web-client',
      features,
    },
    null,
    2,
  )}\n`;
}

export function downloadBlob(name: string, blob: Blob): void {
  const url = URL.createObjectURL(blob);
  const a = document.createElement('a');
  a.href = url;
  a.download = name;
  a.click();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

export function downloadText(name: string, text: string, type = 'application/json'): void {
  downloadBlob(name, new Blob([text], { type }));
}

export async function composePlanPng(container: HTMLElement, title: string): Promise<Blob> {
  await new Promise((resolve) => requestAnimationFrame(() => requestAnimationFrame(resolve)));
  const width = Math.max(1, container.clientWidth);
  const height = Math.max(1, container.clientHeight);
  const ratio = Math.min(2, window.devicePixelRatio || 1);
  const footer = Math.round(54 * ratio);
  const canvas = document.createElement('canvas');
  canvas.width = Math.round(width * ratio);
  canvas.height = Math.round(height * ratio) + footer;
  const ctx = canvas.getContext('2d');
  if (!ctx) throw new Error('2D canvas unavailable');
  ctx.fillStyle = '#f3f0e6';
  ctx.fillRect(0, 0, canvas.width, canvas.height);
  const canvases = [...container.querySelectorAll('canvas')].filter((item) => item.width > 0 && item.height > 0);
  for (const source of canvases) {
    ctx.drawImage(source, 0, 0, canvas.width, canvas.height - footer);
  }
  ctx.fillStyle = '#fbfaf4';
  ctx.fillRect(0, canvas.height - footer, canvas.width, footer);
  ctx.fillStyle = '#9a681e';
  ctx.font = `${12 * ratio}px Noto Sans, sans-serif`;
  ctx.fillText(advisoryCaveat, 12 * ratio, canvas.height - footer + 20 * ratio);
  ctx.fillStyle = '#40545d';
  ctx.font = `${10 * ratio}px Noto Sans Mono, monospace`;
  ctx.fillText(title, 12 * ratio, canvas.height - footer + 39 * ratio);
  return new Promise((resolve, reject) => {
    canvas.toBlob((blob) => (blob ? resolve(blob) : reject(new Error('PNG encoding failed'))), 'image/png');
  });
}
