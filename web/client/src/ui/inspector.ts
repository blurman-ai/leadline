import { surfaceMethods } from '../methods';
import type { ChartPreset, ParamSchema, ParamSpec, ParamValues, RunRecord } from '../types';

export interface InspectorState {
  schema: ParamSchema | null;
  schemaError: string;
  presets: ChartPreset[];
  presetId: string;
  method: string;
  params: ParamValues;
  runs: RunRecord[];
  activeRunId: string | null;
  compareEnabled: boolean;
  compareA: string | null;
  compareB: string | null;
  swipe: number;
}

export interface InspectorCallbacks {
  onPreset(id: string): void;
  onMethod(method: string): void;
  onParam(key: string, value: number | boolean): void;
  onResetParams(): void;
  onRunNow(): void;
  onSelectRun(id: string): void;
  onTogglePin(id: string): void;
  onCompare(enabled: boolean, a: string | null, b: string | null): void;
  onSwipe(value: number): void;
  onExport(kind: 'png' | 'geojson' | 'glb'): void;
}

function el<K extends keyof HTMLElementTagNameMap>(tag: K, className = '', text = ''): HTMLElementTagNameMap[K] {
  const node = document.createElement(tag);
  if (className) node.className = className;
  if (text) node.textContent = text;
  return node;
}

function shortId(id: string): string {
  return `${id.slice(0, 8)}…`;
}

function formatTime(iso: string): string {
  return iso.slice(11, 19);
}

function controlFor(spec: ParamSpec, value: number | boolean, onParam: (key: string, value: number | boolean) => void): HTMLElement {
  const row = el('label', spec.type === 'bool' ? 'check-row param-row' : 'param-row');
  row.title = `${spec.meaning} (${spec.citation})`;
  if (spec.type === 'bool') {
    const input = document.createElement('input');
    input.type = 'checkbox';
    input.checked = Boolean(value);
    input.addEventListener('change', () => onParam(spec.key, input.checked));
    row.appendChild(input);
    row.appendChild(document.createTextNode(spec.key));
    return row;
  }
  const head = el('span', 'param-head');
  const format = (next: number) => `${next.toFixed(spec.ui?.decimals ?? (spec.type === 'int' ? 0 : 2))}${spec.unit === 'x' ? '×' : ` ${spec.unit}`}`;
  head.appendChild(el('span', 'param-name', spec.key));
  const valueLabel = el('span', 'param-value ll-numeric', format(Number(value)));
  head.appendChild(valueLabel);
  row.appendChild(head);
  const input = document.createElement('input');
  const ui = spec.ui;
  input.type = ui ? 'range' : 'number';
  input.min = String(ui?.min ?? spec.min);
  input.max = String(ui?.max ?? spec.max);
  input.step = String(ui?.step ?? (spec.type === 'int' ? 1 : 'any'));
  input.value = String(value);
  input.addEventListener('input', () => {
    const next = spec.type === 'int' ? Number.parseInt(input.value, 10) : Number(input.value);
    if (Number.isFinite(next)) {
      valueLabel.textContent = format(next);
      onParam(spec.key, next);
    }
  });
  row.appendChild(input);
  return row;
}

function renderSchema(container: HTMLElement, schema: ParamSchema, params: ParamValues, onParam: (key: string, value: number | boolean) => void): void {
  for (const [group, specs] of Object.entries(schema.groups).sort((a, b) => a[0].localeCompare(b[0]))) {
    const details = el('details', 'schema-group');
    details.open = group !== 'scheduler';
    details.appendChild(el('summary', '', `${group} parameters`));
    for (const spec of specs) {
      const value = params[spec.key] ?? spec.default;
      details.appendChild(controlFor(spec, value, onParam));
    }
    container.appendChild(details);
  }
}

function renderRuns(container: HTMLElement, state: InspectorState, callbacks: InspectorCallbacks): void {
  const block = el('section', 'control-block runs-block');
  block.appendChild(el('h3', 'section-title', 'Runs'));
  if (!state.runs.length) {
    block.appendChild(el('div', 'muted', 'No runs yet. A recompute is recorded as a run.'));
    container.appendChild(block);
    return;
  }
  for (const run of state.runs.slice().reverse()) {
    const row = el('div', run.id === state.activeRunId ? 'run-row active' : 'run-row');
    const select = el('button', 'run-select');
    select.type = 'button';
    select.addEventListener('click', () => callbacks.onSelectRun(run.id));
    select.appendChild(el('span', 'run-id ll-numeric', shortId(run.id)));
    select.appendChild(el('span', 'run-meta', `${run.request.method} · ${formatTime(run.createdAt)} · ${run.status}`));
    row.appendChild(select);
    const pin = el('button', run.pinned ? 'icon-button active' : 'icon-button', 'pin');
    pin.type = 'button';
    pin.title = 'Pin this run for comparison';
    pin.addEventListener('click', () => callbacks.onTogglePin(run.id));
    row.appendChild(pin);
    block.appendChild(row);
  }
  container.appendChild(block);
}

function renderCompare(container: HTMLElement, state: InspectorState, callbacks: InspectorCallbacks): void {
  const block = el('section', 'control-block');
  block.appendChild(el('h3', 'section-title', 'A/B compare'));
  const enabled = el('label', 'check-row');
  const input = document.createElement('input');
  input.type = 'checkbox';
  input.checked = state.compareEnabled;
  enabled.appendChild(input);
  enabled.appendChild(document.createTextNode('Swipe compare'));
  block.appendChild(enabled);
  const selects: HTMLSelectElement[] = [];
  for (const label of ['A', 'B']) {
    const row = el('label', 'select-row');
    row.appendChild(el('span', '', label));
    const select = document.createElement('select');
    for (const run of state.runs.filter((item) => item.scene)) {
      const option = document.createElement('option');
      option.value = run.id;
      option.textContent = `${shortId(run.id)} ${run.request.method} ${run.pinned ? '· pinned' : ''}`;
      select.appendChild(option);
    }
    select.value = label === 'A' ? state.compareA ?? '' : state.compareB ?? '';
    selects.push(select);
    row.appendChild(select);
    block.appendChild(row);
  }
  const update = () => callbacks.onCompare(input.checked, selects[0]?.value || null, selects[1]?.value || null);
  input.addEventListener('change', update);
  for (const select of selects) select.addEventListener('change', update);
  const swipe = el('label', 'slider-row');
  swipe.appendChild(el('span', '', `Swipe ${(state.swipe * 100).toFixed(0)}%`));
  const slider = document.createElement('input');
  slider.type = 'range';
  slider.min = '0.05';
  slider.max = '0.95';
  slider.step = '0.01';
  slider.value = String(state.swipe);
  slider.addEventListener('input', () => callbacks.onSwipe(Number(slider.value)));
  swipe.appendChild(slider);
  block.appendChild(swipe);
  container.appendChild(block);
}

function renderExports(container: HTMLElement, callbacks: InspectorCallbacks): void {
  const block = el('section', 'control-block export-grid');
  block.appendChild(el('h3', 'section-title', 'Exports'));
  for (const [kind, label] of [
    ['png', 'PNG figure'],
    ['geojson', 'GeoJSON isobaths'],
    ['glb', 'GLB surface'],
  ] as const) {
    const button = el('button', 'secondary-button', label);
    button.type = 'button';
    button.addEventListener('click', () => callbacks.onExport(kind));
    block.appendChild(button);
  }
  const caveat = el('div', 'll-caveat', 'Every export carries the advisory caveat; coordinates are chart-local metres until the gateway transports GEOREF.');
  block.appendChild(caveat);
  container.appendChild(block);
}

export function renderInspector(container: HTMLElement, state: InspectorState, callbacks: InspectorCallbacks): void {
  container.innerHTML = '';
  container.appendChild(el('h2', 'panel-title', 'Inspector'));

  const setup = el('section', 'control-block');
  setup.appendChild(el('h3', 'section-title', 'Run setup'));
  const presetRow = el('label', 'select-row');
  presetRow.appendChild(el('span', '', 'Preset'));
  const preset = document.createElement('select');
  for (const item of state.presets) {
    const option = document.createElement('option');
    option.value = item.id;
    option.textContent = item.label;
    preset.appendChild(option);
  }
  preset.value = state.presetId;
  preset.addEventListener('change', () => callbacks.onPreset(preset.value));
  presetRow.appendChild(preset);
  setup.appendChild(presetRow);
  const methodRow = el('label', 'select-row');
  methodRow.appendChild(el('span', '', 'Method'));
  const method = document.createElement('select');
  for (const value of surfaceMethods) {
    const option = document.createElement('option');
    option.value = value;
    option.textContent = value;
    method.appendChild(option);
  }
  method.value = state.method;
  method.addEventListener('change', () => callbacks.onMethod(method.value));
  methodRow.appendChild(method);
  setup.appendChild(methodRow);
  const runButton = el('button', 'primary-button', 'Recompute now');
  runButton.type = 'button';
  runButton.addEventListener('click', callbacks.onRunNow);
  setup.appendChild(runButton);
  container.appendChild(setup);

  if (state.schema) {
    const schemaBlock = el('section', 'control-block schema-block');
    schemaBlock.appendChild(el('h3', 'section-title', 'Parameters'));
    renderSchema(schemaBlock, state.schema, state.params, callbacks.onParam);
    const reset = el('button', 'secondary-button', 'Schema defaults');
    reset.type = 'button';
    reset.addEventListener('click', callbacks.onResetParams);
    schemaBlock.appendChild(reset);
    container.appendChild(schemaBlock);
  } else {
    container.appendChild(el('div', 'error-card', state.schemaError || 'Parameter schema unavailable.'));
  }

  renderRuns(container, state, callbacks);
  renderCompare(container, state, callbacks);
  renderExports(container, callbacks);
}
