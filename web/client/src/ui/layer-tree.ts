import { rgb01ToHex, tokens } from '@leadline/visual-tokens';

import type { CatalogEntry } from '../rendering';
import type { ProbeLandmark } from '../types';

export interface LayerTreeState {
  catalog: CatalogEntry[];
  visibility: Record<string, boolean>;
  landmarks: ProbeLandmark[];
  verticalExaggeration: number;
  wireframe: boolean;
  confidenceEncoding: boolean;
  confidenceMap: boolean;
  confidenceAvailable: boolean;
  sectionMode: boolean;
  depthRange: [number, number];
  sliceLevel: number;
}

export interface LayerTreeCallbacks {
  onVisibility(name: string, visible: boolean): void;
  onVerticalExaggeration(value: number): void;
  onWireframe(value: boolean): void;
  onConfidenceEncoding(value: boolean): void;
  onConfidenceMap(value: boolean): void;
  onSliceLevel(value: number): void;
  onSectionMode(value: boolean): void;
  onLandmark(name: string): void;
}

function el<K extends keyof HTMLElementTagNameMap>(tag: K, className = '', text = ''): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text) node.textContent = text;
  return node;
}

function checkbox(label: string, checked: boolean, onChange: (value: boolean) => void, color?: string): HTMLLabelElement {
  const row = el('label', 'check-row');
  const input = document.createElement('input');
  input.type = 'checkbox';
  input.checked = checked;
  input.addEventListener('change', () => onChange(input.checked));
  row.appendChild(input);
  if (color) {
    const swatch = el('span', 'swatch');
    swatch.style.background = color;
    row.appendChild(swatch);
  }
  row.appendChild(document.createTextNode(label));
  return row;
}

function legendRow(style: string, text: string): HTMLDivElement {
  const row = el('div', 'legend-row');
  const sample = el('span', 'legend-sample');
  sample.style.background = style;
  row.append(sample, document.createTextNode(text));
  return row;
}

export function confidenceLegend(available: boolean): HTMLElement {
  if (!available) return el('p', 'legend-note', 'This run carries no support values: depth colours are shown.');
  const stops = tokens.confidence.supportRamp.map(([at, ...rgb]) => `${rgb01ToHex(rgb)} ${100 * at}%`);
  const box = el('div', 'confidence-legend');
  const scale = el('div', 'legend-scale');
  scale.style.background = `linear-gradient(90deg, ${stops.join(', ')})`;
  const ends = el('div', 'legend-ends');
  ends.append(el('span', '', 'far from charted depths'), el('span', '', 'on a charted depth'));
  box.append(
    scale,
    ends,
    legendRow('repeating-linear-gradient(135deg, #213a4a 0 1px, transparent 1px 5px)', 'Hatched: the depth is assumed'),
    legendRow(tokens.color.light.land ?? '', 'Land'),
    legendRow('repeating-linear-gradient(90deg, #16778e 0 6px, transparent 6px 11px)', 'Dashed isobath: its course is assumed'),
    el('p', 'legend-note', 'The colour follows the distance to the nearest charted sounding or isobath and has no borders. It promises no accuracy. Point at a place to read what its depth rests on.'),
  );
  return box;
}

export function renderLayerTree(container: HTMLElement, state: LayerTreeState, callbacks: LayerTreeCallbacks): void {
  container.innerHTML = '';
  const title = el('h2', 'panel-title', 'Chart table');
  container.appendChild(title);

  const controls = el('section', 'control-block');
  controls.appendChild(el('h3', 'section-title', 'Surface view'));
  const vexRow = el('label', 'slider-row');
  vexRow.appendChild(el('span', '', `Vertical ×${state.verticalExaggeration.toFixed(0)}`));
  const vex = document.createElement('input');
  vex.type = 'range';
  vex.min = '1';
  vex.max = '30';
  vex.step = '1';
  vex.value = String(state.verticalExaggeration);
  vex.addEventListener('input', () => callbacks.onVerticalExaggeration(Number(vex.value)));
  vexRow.appendChild(vex);
  controls.appendChild(vexRow);
  controls.appendChild(checkbox('Wireframe', state.wireframe, callbacks.onWireframe));
  controls.appendChild(checkbox('Confidence transparency + hatch', state.confidenceEncoding, callbacks.onConfidenceEncoding));
  controls.appendChild(checkbox('Confidence map (green to red)', state.confidenceMap, callbacks.onConfidenceMap));
  if (state.confidenceMap) controls.appendChild(confidenceLegend(state.confidenceAvailable));
  const sliceRow = el('label', 'slider-row');
  sliceRow.appendChild(el('span', 'slice-value', `Depth slice L = ${state.sliceLevel.toFixed(2)} m`));
  const slice = document.createElement('input');
  slice.type = 'range';
  slice.min = String(state.depthRange[0]);
  slice.max = String(state.depthRange[1]);
  slice.step = String(Math.max(0.01, (state.depthRange[1] - state.depthRange[0]) / 120));
  slice.value = String(state.sliceLevel);
  slice.addEventListener('input', () => callbacks.onSliceLevel(Number(slice.value)));
  sliceRow.appendChild(slice);
  controls.appendChild(sliceRow);
  const sectionButton = el('button', state.sectionMode ? 'primary-button active' : 'primary-button', 'Draw section');
  sectionButton.type = 'button';
  sectionButton.addEventListener('click', () => callbacks.onSectionMode(!state.sectionMode));
  controls.appendChild(sectionButton);
  container.appendChild(controls);

  const tree = el('section', 'control-block layer-list');
  tree.appendChild(el('h3', 'section-title', 'Layers'));
  const groups = new Map<string, CatalogEntry[]>();
  for (const entry of state.catalog) {
    const rows = groups.get(entry.group) ?? [];
    rows.push(entry);
    groups.set(entry.group, rows);
  }
  for (const [group, entries] of [...groups.entries()].sort((a, b) => a[0].localeCompare(b[0]))) {
    const details = el('details', 'layer-group');
    details.open = true;
    details.appendChild(el('summary', '', group));
    for (const entry of entries) {
      details.appendChild(
        checkbox(entry.label, state.visibility[entry.name] !== false, (visible) => callbacks.onVisibility(entry.name, visible), entry.color),
      );
    }
    tree.appendChild(details);
  }
  container.appendChild(tree);

  if (state.landmarks.length) {
    const landmarks = el('section', 'control-block');
    landmarks.appendChild(el('h3', 'section-title', 'Fly here'));
    for (const landmark of state.landmarks) {
      const button = el('button', 'link-button', landmark.name);
      button.type = 'button';
      button.addEventListener('click', () => callbacks.onLandmark(landmark.name));
      landmarks.appendChild(button);
    }
    container.appendChild(landmarks);
  }
}
