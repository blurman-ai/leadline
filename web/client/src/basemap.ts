import type { FeatureCollection, LineString } from 'geojson';
import type { StyleSpecification } from 'maplibre-gl';

import { sceneFocusBounds, type ChartProjection } from './scene';
import type { ProbeScene } from './types';

export function chartPlateStyle(): StyleSpecification {
  return {
    version: 8,
    name: 'leadline-chart-plate',
    sources: {
      'plate-grid': {
        type: 'geojson',
        data: { type: 'FeatureCollection', features: [] },
      },
    },
    layers: [
      {
        id: 'paper',
        type: 'background',
        paint: { 'background-color': '#f3f0e6' },
      },
      {
        id: 'plate-grid-minor',
        type: 'line',
        source: 'plate-grid',
        filter: ['==', ['get', 'major'], 0],
        paint: { 'line-color': '#d7d1bf', 'line-width': 0.55, 'line-opacity': 0.7 },
      },
      {
        id: 'plate-grid-major',
        type: 'line',
        source: 'plate-grid',
        filter: ['==', ['get', 'major'], 1],
        paint: { 'line-color': '#b8c2c3', 'line-width': 1.05, 'line-opacity': 0.86 },
      },
    ],
  };
}

function gridStep(span: number): number {
  const target = span / 7;
  const power = 10 ** Math.floor(Math.log10(target));
  for (const factor of [1, 2, 5, 10]) {
    if (power * factor >= target) return power * factor;
  }
  return power * 10;
}

export function chartGrid(scene: ProbeScene, projection: ChartProjection): FeatureCollection<LineString> {
  const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
  const step = gridStep(Math.max(xmax - xmin, ymax - ymin));
  const features: FeatureCollection<LineString>['features'] = [];
  const addLine = (coordinates: [number, number][], major: number) => {
    features.push({
      type: 'Feature',
      properties: { major },
      geometry: { type: 'LineString', coordinates },
    });
  };
  const x0 = Math.floor(xmin / step) * step;
  for (let x = x0; x <= xmax + step * 0.5; x += step) {
    const a = projection.toLonLat([x, ymin]);
    const b = projection.toLonLat([x, ymax]);
    addLine([a, b], Math.round(x / step) % 5 === 0 ? 1 : 0);
  }
  const y0 = Math.floor(ymin / step) * step;
  for (let y = y0; y <= ymax + step * 0.5; y += step) {
    const a = projection.toLonLat([xmin, y]);
    const b = projection.toLonLat([xmax, y]);
    addLine([a, b], Math.round(y / step) % 5 === 0 ? 1 : 0);
  }
  return { type: 'FeatureCollection', features };
}
