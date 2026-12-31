import { Deck, MapView, OrbitView, type MapViewState, type OrbitViewState, type PickingInfo } from '@deck.gl/core';
import { MapboxOverlay } from '@deck.gl/mapbox';
import { Map as MapLibreMap, type GeoJSONSource } from 'maplibre-gl';

import { cancelRun, fetchScene, fetchSchema, observeRun, submitRun } from './api';
import { chartGrid, chartPlateStyle } from './basemap';
import { advisoryCaveat, composePlanPng, downloadBlob, downloadText, encodeGlbSurface, isobathsGeoJson } from './exporters';
import { presetById, chartPresets } from './presets';
import { buildDeckLayers, buildCatalog, type CatalogEntry } from './rendering';
import { defaultLayerVisible, displaySurfaces, finiteScene, hasSupport, makeChartProjection, sceneDepthRange, sceneFocusBounds, sceneMeanDepth, sceneSpan, type ChartProjection } from './scene';
import { defaultMethod, methodFromLink } from './methods';
import { canonicalParams, normalizeParams, schemaDefaults } from './schema';
import { buildSectionProfile } from './section';
import type { ParamSchema, ParamValues, ProbeScene, RunRecord, RunRequest, SectionPoints, Vec2 } from './types';
import { CommandPalette, type CommandItem } from './ui/command-palette';
import { renderInspector } from './ui/inspector';
import { renderLayerTree } from './ui/layer-tree';
import { renderSectionDrawer } from './ui/section-drawer';
import { readWorkspaceHash, writeWorkspaceHash } from './url-state';

interface Shell {
  root: HTMLDivElement;
  status: HTMLDivElement;
  layerPanel: HTMLElement;
  inspectorPanel: HTMLElement;
  planRegion: HTMLDivElement;
  mapHost: HTMLDivElement;
  compareHost: HTMLDivElement;
  compareDivider: HTMLDivElement;
  compareTagA: HTMLDivElement;
  compareTagB: HTMLDivElement;
  orbitHost: HTMLDivElement;
  sectionDrawer: HTMLElement;
  commandButton: HTMLButtonElement;
  shareButton: HTMLButtonElement;
  layersButton: HTMLButtonElement;
  inspectorButton: HTMLButtonElement;
}

function div(className = '', text = ''): HTMLDivElement {
  const node = document.createElement('div');
  if (className) node.className = className;
  if (text) node.textContent = text;
  return node;
}

function button(className: string, text: string): HTMLButtonElement {
  const node = document.createElement('button');
  node.type = 'button';
  node.className = className;
  node.textContent = text;
  return node;
}

function buildShell(host: HTMLElement): Shell {
  host.innerHTML = '';
  const root = div('workspace-shell');
  const topbar = div('topbar');
  topbar.appendChild(div('brand', 'leadline workspace'));
  const caveat = div('advisory-pill', 'Advisory reconstruction — not navigation depth');
  caveat.title = advisoryCaveat;
  topbar.appendChild(caveat);
  topbar.appendChild(div('spacer'));
  const status = div('run-status', 'starting…');
  topbar.appendChild(status);
  const layersButton = button('secondary-button panel-toggle', 'Layers');
  const inspectorButton = button('secondary-button panel-toggle', 'Inspector');
  const shareButton = button('secondary-button', 'Share');
  const commandButton = button('secondary-button', '⌘K');
  topbar.append(layersButton, inspectorButton, shareButton, commandButton);
  root.appendChild(topbar);

  const layerPanel = document.createElement('aside');
  layerPanel.className = 'side-panel';
  root.appendChild(layerPanel);
  const center = div('center-column');
  const planRegion = div('plan-region');
  const mapHost = div('map-host');
  const compareHost = div('deck-compare-host hidden');
  const compareDivider = div('compare-divider hidden');
  const compareTagA = div('compare-tag a hidden', 'A');
  const compareTagB = div('compare-tag b hidden', 'B');
  const plateNote = div('local-plate-note', 'Local chart plate. Geographic underlay awaits a gateway GEOREF field.');
  const orbitDock = div('orbit-dock');
  orbitDock.appendChild(div('orbit-title', 'synced 3D'));
  const orbitHost = div('orbit-host');
  orbitDock.appendChild(orbitHost);
  planRegion.append(mapHost, compareHost, compareDivider, compareTagA, compareTagB, plateNote, orbitDock);
  const sectionDrawer = document.createElement('section');
  sectionDrawer.className = 'section-drawer';
  center.append(planRegion, sectionDrawer);
  root.appendChild(center);
  const inspectorPanel = document.createElement('aside');
  inspectorPanel.className = 'inspector-panel';
  root.appendChild(inspectorPanel);
  host.appendChild(root);
  return {
    root,
    status,
    layerPanel,
    inspectorPanel,
    planRegion,
    mapHost,
    compareHost,
    compareDivider,
    compareTagA,
    compareTagB,
    orbitHost,
    sectionDrawer,
    commandButton,
    shareButton,
    layersButton,
    inspectorButton,
  };
}

function requestFor(presetId: string, method: string, params: ParamValues): RunRequest {
  const preset = presetById(presetId);
  return {
    chart: preset.chart,
    method,
    crop: preset.crop ?? null,
    params: canonicalParams(params),
  };
}

function makeRunRecord(id: string, presetId: string, request: RunRequest): RunRecord {
  return {
    id,
    presetId,
    request,
    status: 'queued',
    progress: 0,
    createdAt: new Date().toISOString(),
    pinned: false,
  };
}

export class WorkspaceApp {
  private readonly shell: Shell;
  private readonly apiBase: string;
  private readonly palette: CommandPalette;
  private map: MapLibreMap | null = null;
  private overlay: MapboxOverlay | null = null;
  private compareDeck: Deck<MapView> | null = null;
  private orbitDeck: Deck<OrbitView> | null = null;
  private orbitViewState: OrbitViewState = { target: [0, 0, 0], zoom: 0, rotationX: 52, rotationOrbit: -32 };
  private projection: ChartProjection | null = null;
  private mapReady = false;
  private schema: ParamSchema | null = null;
  private schemaError = '';
  private params: ParamValues = {};
  private presetId = chartPresets[0]!.id;
  private method = defaultMethod;
  private readonly runs = new Map<string, RunRecord>();
  private activeRunId: string | null = null;
  private visibility: Record<string, boolean> = {};
  private catalog: CatalogEntry[] = [];
  private verticalExaggeration = 8;
  private sliceLevel: number | null = null;
  private slicePresetKey = '';
  private wireframe = false;
  private confidenceEncoding = true;
  private confidenceMap = false;
  private sectionMode = false;
  private pendingSectionPoint: Vec2 | null = null;
  private section: SectionPoints | null = null;
  private compareEnabled = false;
  private compareA: string | null = null;
  private compareB: string | null = null;
  private swipe = 0.5;
  private latestRunSequence = 0;
  private recomputeTimer = 0;
  private fittedPresetKey = '';
  private notice = '';

  constructor(host: HTMLElement) {
    this.shell = buildShell(host);
    const query = new URLSearchParams(window.location.search);
    this.apiBase = query.get('api') ?? import.meta.env.VITE_LEADLINE_API ?? '/api';
    this.palette = new CommandPalette(this.shell.root);
    this.wireEvents();
    this.initializeViews();
  }

  async start(): Promise<void> {
    this.render();
    try {
      this.schema = await fetchSchema(this.apiBase);
      this.params = schemaDefaults(this.schema);
      this.applySharedState();
    } catch (error) {
      this.schemaError = error instanceof Error ? error.message : String(error);
      this.setNotice(`Gateway schema unavailable: ${this.schemaError}`);
    }
    this.render();
    if (!this.schema) return;
    const shared = readWorkspaceHash(window.location.hash);
    let activated = false;
    if (shared.runId) activated = await this.loadSharedRun(shared.runId, true);
    if (!activated) await this.startRecompute();
    if (shared.compareA && shared.compareB) {
      this.compareEnabled = true;
      this.compareA = shared.compareA;
      this.compareB = shared.compareB;
      this.swipe = shared.swipe ?? 0.5;
      await Promise.all([this.ensureScene(shared.compareA), this.ensureScene(shared.compareB)]);
      if (shared.compareA) this.activeRunId = shared.compareA;
      this.render();
    }
  }

  private applySharedState(): void {
    if (!this.schema) return;
    const shared = readWorkspaceHash(window.location.hash);
    if (shared.presetId) this.presetId = presetById(shared.presetId).id;
    this.method = methodFromLink(shared.method);
    if (shared.params) {
      try {
        this.params = normalizeParams(this.schema, shared.params);
      } catch (error) {
        this.setNotice(`Shared parameters rejected: ${error instanceof Error ? error.message : String(error)}`);
      }
    }
    if (shared.section) this.sectionMode = true;
  }

  private initializeViews(): void {
    const map = new MapLibreMap({
      container: this.shell.mapHost,
      style: chartPlateStyle(),
      center: [0, 0],
      zoom: 4,
      bearing: 0,
      pitch: 0,
      dragRotate: false,
      pitchWithRotate: false,
      canvasContextAttributes: { preserveDrawingBuffer: true },
      attributionControl: false,
    });
    this.map = map;
    this.overlay = new MapboxOverlay({
      layers: [],
      onClick: (info) => this.onPlanClick(info),
      getTooltip: (info) => this.tooltip(info),
    });
    map.addControl(this.overlay);
    map.on('load', () => {
      this.mapReady = true;
      this.updateBasemapGrid();
      this.fitScene(true);
      this.updateVisualization();
    });
    map.on('move', () => {
      this.syncCompareCamera();
      this.syncOrbitTarget();
    });

    this.compareDeck = new Deck<MapView>({
      parent: this.shell.compareHost,
      views: new MapView({ id: 'compare' }),
      controller: false,
      viewState: { longitude: 0, latitude: 0, zoom: 4, bearing: 0, pitch: 0 },
      layers: [],
      useDevicePixels: true,
      style: { position: 'absolute', inset: '0', pointerEvents: 'none' },
    });
    this.orbitDeck = new Deck<OrbitView>({
      parent: this.shell.orbitHost,
      views: new OrbitView({ id: 'orbit', orbitAxis: 'Z', fovy: 42, near: 0.1, far: 10_000_000 }),
      controller: true,
      viewState: this.orbitViewState,
      onViewStateChange: (params) => {
        this.orbitViewState = params.viewState as OrbitViewState;
        this.orbitDeck?.setProps({ viewState: this.orbitViewState });
      },
      layers: [],
      useDevicePixels: true,
    });
  }

  private wireEvents(): void {
    this.shell.commandButton.addEventListener('click', () => this.openCommands());
    this.shell.layersButton.addEventListener('click', () => {
      this.shell.root.classList.toggle('show-left');
      this.shell.root.classList.remove('show-right');
    });
    this.shell.inspectorButton.addEventListener('click', () => {
      this.shell.root.classList.toggle('show-right');
      this.shell.root.classList.remove('show-left');
    });
    this.shell.shareButton.addEventListener('click', () => void this.copyShareUrl());
    window.addEventListener('keydown', (event) => {
      if ((event.metaKey || event.ctrlKey) && event.key.toLowerCase() === 'k') {
        this.openCommands();
        event.preventDefault();
      } else if (event.key === 'Escape' && this.sectionMode) {
        this.sectionMode = false;
        this.pendingSectionPoint = null;
        this.render();
      }
    });
    const drag = (clientX: number) => {
      const rect = this.shell.planRegion.getBoundingClientRect();
      this.swipe = Math.min(0.95, Math.max(0.05, (clientX - rect.left) / Math.max(1, rect.width)));
      this.updateCompareChrome();
      this.updateHash();
    };
    this.shell.compareDivider.addEventListener('pointerdown', (event) => {
      this.shell.compareDivider.setPointerCapture(event.pointerId);
      const move = (moveEvent: PointerEvent) => drag(moveEvent.clientX);
      const up = () => {
        window.removeEventListener('pointermove', move);
        window.removeEventListener('pointerup', up);
      };
      window.addEventListener('pointermove', move);
      window.addEventListener('pointerup', up);
    });
  }

  private activeScene(): ProbeScene | null {
    const id = this.activeRunId;
    return id ? this.runs.get(id)?.scene ?? null : null;
  }

  private compareScene(): ProbeScene | null {
    return this.compareEnabled && this.compareB ? this.runs.get(this.compareB)?.scene ?? null : null;
  }

  private setNotice(text: string): void {
    this.notice = text;
    this.shell.status.textContent = text;
  }

  private render(): void {
    const scene = this.activeScene();
    if (scene && finiteScene(scene)) {
      this.catalog = buildCatalog(scene);
      this.ensureVisibility();
    }
    let depthRange: [number, number] = [0, 1];
    if (scene) {
      depthRange = sceneDepthRange(scene);
      if (this.slicePresetKey !== this.presetId || this.sliceLevel === null || this.sliceLevel < depthRange[0] || this.sliceLevel > depthRange[1]) {
        this.slicePresetKey = this.presetId;
        this.sliceLevel = sceneMeanDepth(scene);
      }
    }
    renderLayerTree(this.shell.layerPanel, {
      catalog: this.catalog,
      visibility: this.visibility,
      landmarks: scene?.landmarks ?? [],
      verticalExaggeration: this.verticalExaggeration,
      wireframe: this.wireframe,
      confidenceEncoding: this.confidenceEncoding,
      confidenceMap: this.confidenceMap,
      confidenceAvailable: scene ? displaySurfaces(scene).some(hasSupport) : false,
      sectionMode: this.sectionMode,
      depthRange,
      sliceLevel: this.sliceLevel ?? (depthRange[0] + depthRange[1]) / 2,
    }, {
      onVisibility: (name, visible) => {
        this.visibility[name] = visible;
        this.render();
      },
      onVerticalExaggeration: (value) => {
        this.verticalExaggeration = value;
        this.render();
      },
      onWireframe: (value) => {
        this.wireframe = value;
        this.render();
      },
      onConfidenceEncoding: (value) => {
        this.confidenceEncoding = value;
        this.render();
      },
      onConfidenceMap: (value) => {
        this.confidenceMap = value;
        this.render();
      },
      onSliceLevel: (value) => {
        this.sliceLevel = value;
        this.updateVisualization();
        this.renderLayerOnlyLabel(value);
      },
      onSectionMode: (value) => {
        this.sectionMode = value;
        this.pendingSectionPoint = null;
        this.render();
      },
      onLandmark: (name) => this.flyToLandmark(name),
    });

    renderInspector(this.shell.inspectorPanel, {
      schema: this.schema,
      schemaError: this.schemaError,
      presets: chartPresets,
      presetId: this.presetId,
      method: this.method,
      params: this.params,
      runs: [...this.runs.values()],
      activeRunId: this.activeRunId,
      compareEnabled: this.compareEnabled,
      compareA: this.compareA,
      compareB: this.compareB,
      swipe: this.swipe,
    }, {
      onPreset: (id) => {
        this.presetId = id;
        this.scheduleRecompute(0);
        this.render();
      },
      onMethod: (method) => {
        this.method = method;
        this.scheduleRecompute(0);
        this.render();
      },
      onParam: (key, value) => {
        this.params[key] = value;
        this.scheduleRecompute(180);
        this.updateHash();
      },
      onResetParams: () => {
        if (this.schema) this.params = schemaDefaults(this.schema);
        this.scheduleRecompute(0);
        this.render();
      },
      onRunNow: () => void this.startRecompute(),
      onSelectRun: (id) => {
        for (const run of this.runs.values()) run.autoActivate = false;
        this.activeRunId = id;
        this.compareEnabled = false;
        this.render();
      },
      onTogglePin: (id) => {
        const run = this.runs.get(id);
        if (run) run.pinned = !run.pinned;
        this.render();
      },
      onCompare: (enabled, a, b) => {
        this.compareEnabled = enabled;
        this.compareA = a;
        this.compareB = b;
        if (enabled && a) this.activeRunId = a;
        void this.prepareCompare();
        this.render();
      },
      onSwipe: (value) => {
        this.swipe = value;
        this.updateCompareChrome();
        this.updateHash();
      },
      onExport: (kind) => void this.export(kind),
    });
    this.renderSection();
    this.updateVisualization();
    this.updateCompareChrome();
    this.updateStatus();
    this.updateHash();
  }

  private ensureVisibility(): void {
    let surfaceIndex = 0;
    for (const entry of this.catalog) {
      if (this.visibility[entry.name] === undefined) {
        this.visibility[entry.name] = defaultLayerVisible(entry.name, surfaceIndex);
      }
      if (entry.kind === 'surface') surfaceIndex += 1;
    }
  }

  private visibleSurfaceNames(): Set<string> {
    return new Set(this.catalog.filter((entry) => entry.kind === 'surface' && this.visibility[entry.name] !== false).map((entry) => entry.name));
  }

  private renderLayerOnlyLabel(value: number): void {
    const label = this.shell.layerPanel.querySelector('.slice-value');
    if (label) label.textContent = `Depth slice L = ${value.toFixed(2)} m`;
  }

  private renderSection(): void {
    const scene = this.activeScene();
    const profile = scene && this.section
      ? buildSectionProfile(scene, this.section, this.visibleSurfaceNames(), this.visibility)
      : null;
    this.shell.sectionDrawer.classList.toggle('closed', !this.sectionMode && !profile);
    renderSectionDrawer(this.shell.sectionDrawer, {
      open: this.sectionMode || Boolean(profile),
      armed: this.sectionMode,
      pendingPoint: this.pendingSectionPoint !== null,
      profile,
      message: profile ? 'Profile follows the amber line on the plan.' : '',
    });
  }

  private updateVisualization(): void {
    const scene = this.activeScene();
    if (!scene || !finiteScene(scene)) {
      this.overlay?.setProps({ layers: [] });
      this.orbitDeck?.setProps({ layers: [] });
      this.compareDeck?.setProps({ layers: [] });
      return;
    }
    this.projection = makeChartProjection(scene);
    this.updateBasemapGrid();
    const options = {
      projection: this.projection,
      visible: this.visibility,
      wireframe: this.wireframe,
      confidenceEncoding: this.confidenceEncoding,
      confidenceMap: this.confidenceMap,
      verticalExaggeration: this.verticalExaggeration,
      section: this.section,
      sliceLevel: this.sliceLevel,
    };
    this.overlay?.setProps({
      layers: buildDeckLayers(scene, { ...options, mode: 'plan', idPrefix: 'plan-a' }),
      onClick: (info: PickingInfo) => this.onPlanClick(info),
      getTooltip: (info: PickingInfo) => this.tooltip(info),
    });
    this.orbitDeck?.setProps({
      layers: buildDeckLayers(scene, { ...options, mode: 'orbit', idPrefix: 'orbit-a' }),
      viewState: this.orbitViewState,
    });
    const other = this.compareScene();
    if (this.compareEnabled && other) {
      const compareProjection = makeChartProjection(other);
      this.compareDeck?.setProps({
        layers: buildDeckLayers(other, {
          ...options,
          projection: compareProjection,
          mode: 'plan',
          idPrefix: 'plan-b',
        }),
      });
    } else {
      this.compareDeck?.setProps({ layers: [] });
    }
    this.fitScene(false);
    this.syncCompareCamera();
  }

  private updateBasemapGrid(): void {
    const scene = this.activeScene();
    if (!scene || !this.mapReady || !this.projection) return;
    const source = this.map?.getSource('plate-grid') as GeoJSONSource | undefined;
    source?.setData(chartGrid(scene, this.projection));
  }

  private fitScene(force: boolean): void {
    const scene = this.activeScene();
    if (!scene || !this.map || !this.mapReady || !this.projection) return;
    const key = `${this.presetId}:${scene.bbox.slice(0, 4).join(',')}`;
    if (!force && this.fittedPresetKey === key) return;
    const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
    const sw = this.projection.toLonLat([xmin, ymin]);
    const ne = this.projection.toLonLat([xmax, ymax]);
    this.map.fitBounds(
      [
        [Math.min(sw[0], ne[0]), Math.min(sw[1], ne[1])],
        [Math.max(sw[0], ne[0]), Math.max(sw[1], ne[1])],
      ],
      { padding: 48, duration: 0 },
    );
    this.fittedPresetKey = key;
    this.fitOrbit(scene);
  }

  private fitOrbit(scene: ProbeScene): void {
    const width = Math.max(240, this.shell.orbitHost.clientWidth || 360);
    const height = Math.max(180, this.shell.orbitHost.clientHeight || 220);
    const span = sceneSpan(scene);
    const zoom = Math.log2(Math.min(width, height) / (span * 1.18));
    this.orbitViewState = { ...this.orbitViewState, target: [0, 0, 0], zoom };
    this.orbitDeck?.setProps({ viewState: this.orbitViewState });
  }

  private syncCompareCamera(): void {
    if (!this.map || !this.compareDeck) return;
    const center = this.map.getCenter();
    const viewState: MapViewState = {
      longitude: center.lng,
      latitude: center.lat,
      zoom: this.map.getZoom(),
      bearing: this.map.getBearing(),
      pitch: this.map.getPitch(),
    };
    this.compareDeck.setProps({ viewState });
  }

  private syncOrbitTarget(): void {
    const scene = this.activeScene();
    if (!scene || !this.map || !this.projection) return;
    const center = this.map.getCenter();
    const [x, y] = this.projection.fromLonLat([center.lng, center.lat]);
    const [xmin, ymin, xmax, ymax] = sceneFocusBounds(scene);
    const target: [number, number, number] = [x - (xmin + xmax) / 2, y - (ymin + ymax) / 2, 0];
    const [tx, ty, tz] = this.orbitViewState.target;
    if (Math.hypot(tx - target[0], ty - target[1], tz - target[2]) < 1e-6) return;
    this.orbitViewState = { ...this.orbitViewState, target };
    this.orbitDeck?.setProps({ viewState: this.orbitViewState });
  }

  private tooltip(info: PickingInfo): { text: string } | null {
    const object = info.object as { label?: string } | undefined;
    const { describe } = (info.layer?.props ?? {}) as { describe?: (object: unknown) => string };
    const text = object && describe ? describe(object) : object?.label;
    return text ? { text } : null;
  }

  private onPlanClick(info: PickingInfo): void {
    if (!this.sectionMode || !this.projection) return;
    const coordinate = info.coordinate;
    if (!coordinate || coordinate.length < 2) return;
    const point = this.projection.fromLonLat([coordinate[0] ?? 0, coordinate[1] ?? 0]);
    if (!this.pendingSectionPoint) {
      this.pendingSectionPoint = point;
    } else {
      this.section = { a: this.pendingSectionPoint, b: point };
      this.pendingSectionPoint = null;
      this.sectionMode = false;
    }
    this.render();
  }

  private scheduleRecompute(delayMs: number): void {
    window.clearTimeout(this.recomputeTimer);
    this.recomputeTimer = window.setTimeout(() => void this.startRecompute(), delayMs);
  }

  private async startRecompute(): Promise<void> {
    if (!this.schema) return;
    const sequence = ++this.latestRunSequence;
    const request = requestFor(this.presetId, this.method, this.params);
    try {
      const submission = await submitRun(this.apiBase, request);
      const record = makeRunRecord(submission.id, this.presetId, request);
      record.autoActivate = true;
      record.status = submission.status;
      record.progress = submission.progress;
      this.runs.set(record.id, record);
      for (const previous of this.runs.values()) {
        if (previous.id === record.id || !previous.autoActivate || ['completed', 'failed', 'cancelled'].includes(previous.status)) continue;
        void cancelRun(this.apiBase, previous.id).catch(() => undefined);
      }
      this.observe(record.id, sequence);
      this.render();
    } catch (error) {
      this.setNotice(`Run submission failed: ${error instanceof Error ? error.message : String(error)}`);
    }
  }

  private observe(id: string, sequence: number): void {
    observeRun(this.apiBase, id, (status) => {
      const record = this.runs.get(id);
      if (!record) return;
      record.status = status.status;
      record.progress = status.progress;
      if (status.error?.message) record.error = status.error.message;
      else delete record.error;
      if (status.status === 'completed') void this.completeRun(id, sequence);
      this.updateStatus();
    });
  }

  private async completeRun(id: string, sequence: number): Promise<void> {
    const record = this.runs.get(id);
    if (!record || record.scene) return;
    try {
      record.scene = await fetchScene(this.apiBase, id);
      record.status = 'completed';
      record.progress = 100;
      if (record.autoActivate && sequence === this.latestRunSequence && !this.compareEnabled) this.activeRunId = id;
      this.render();
    } catch (error) {
      record.status = 'failed';
      record.error = error instanceof Error ? error.message : String(error);
      this.render();
    }
  }

  private async loadSharedRun(id: string, activate: boolean): Promise<boolean> {
    const request = requestFor(this.presetId, this.method, this.params);
    const record = makeRunRecord(id, this.presetId, request);
    this.runs.set(id, record);
    return this.finishSharedRun(id, activate);
  }

  private async finishSharedRun(id: string, activate: boolean): Promise<boolean> {
    const record = this.runs.get(id);
    if (!record) return false;
    try {
      record.scene = await fetchScene(this.apiBase, id);
      record.status = 'completed';
      record.progress = 100;
      if (activate) this.activeRunId = id;
      this.render();
      return true;
    } catch {
      this.runs.delete(id);
      return false;
    }
  }

  private async ensureScene(id: string): Promise<boolean> {
    const existing = this.runs.get(id);
    if (existing?.scene) return true;
    if (!existing) {
      const request = requestFor(this.presetId, this.method, this.params);
      this.runs.set(id, makeRunRecord(id, this.presetId, request));
    }
    return this.finishSharedRun(id, false);
  }

  private async prepareCompare(): Promise<void> {
    if (!this.compareEnabled || !this.compareA || !this.compareB) return;
    await Promise.all([this.ensureScene(this.compareA), this.ensureScene(this.compareB)]);
    this.render();
  }

  private updateStatus(): void {
    if (this.notice) {
      this.shell.status.textContent = this.notice;
      this.notice = '';
      return;
    }
    const active = this.activeRunId ? this.runs.get(this.activeRunId) : null;
    const running = [...this.runs.values()].find((run) => !['completed', 'failed', 'cancelled'].includes(run.status));
    if (running) {
      this.shell.status.textContent = `${running.status} ${running.progress}% · ${running.id.slice(0, 8)}`;
    } else if (active?.scene) {
      const provenance = active.scene.provenance;
      this.shell.status.textContent = `${active.status} · ${provenance?.method ?? active.request.method} · #${provenance?.params_hash ?? '—'}`;
    } else {
      this.shell.status.textContent = 'waiting for gateway';
    }
  }

  private updateCompareChrome(): void {
    const enabled = this.compareEnabled && Boolean(this.compareScene());
    this.shell.compareHost.classList.toggle('hidden', !enabled);
    this.shell.compareDivider.classList.toggle('hidden', !enabled);
    this.shell.compareTagA.classList.toggle('hidden', !enabled);
    this.shell.compareTagB.classList.toggle('hidden', !enabled);
    if (!enabled) return;
    const percent = this.swipe * 100;
    this.shell.compareHost.style.clipPath = `inset(0 0 0 ${percent}%)`;
    this.shell.compareDivider.style.left = `${percent}%`;
    if (this.compareA) this.shell.compareTagA.textContent = `A ${this.compareA.slice(0, 8)}`;
    if (this.compareB) this.shell.compareTagB.textContent = `B ${this.compareB.slice(0, 8)}`;
  }

  private updateHash(): void {
    if (!this.schema || !this.activeRunId) return;
    const shareState = {
      presetId: this.presetId,
      method: this.method,
      params: canonicalParams(this.params),
      runId: this.activeRunId,
      swipe: this.swipe,
      section: this.sectionMode,
      ...(this.compareEnabled && this.compareA ? { compareA: this.compareA } : {}),
      ...(this.compareEnabled && this.compareB ? { compareB: this.compareB } : {}),
    };
    const hash = writeWorkspaceHash(shareState);
    window.history.replaceState(null, '', hash);
  }

  private flyToLandmark(name: string): void {
    const scene = this.activeScene();
    const landmark = scene?.landmarks?.find((item) => item.name === name);
    if (!landmark || !this.map || !this.projection) return;
    const [lon, lat] = this.projection.toLonLat([landmark.at[0], landmark.at[1]]);
    const radiusDeg = Math.max(1e-5, (landmark.radius * 4) / 111320);
    const zoom = Math.min(18, Math.max(4, Math.log2(180 / radiusDeg) - 1));
    this.map.flyTo({ center: [lon, lat], zoom, duration: 650 });
  }

  private async export(kind: 'png' | 'geojson' | 'glb'): Promise<void> {
    const scene = this.activeScene();
    if (!scene) {
      this.setNotice('No completed scene to export.');
      return;
    }
    try {
      if (kind === 'png') {
        const title = `${scene.provenance?.method ?? 'unknown'} · params ${scene.provenance?.params_hash ?? 'unknown'} · chart-local metres`;
        const blob = await composePlanPng(this.shell.planRegion, title);
        downloadBlob('leadline-advisory-figure.png', blob);
      } else if (kind === 'geojson') {
        downloadText('leadline-isobaths.geojson', isobathsGeoJson(scene));
      } else {
        const surface = scene.surfaces?.[0];
        if (!surface) throw new Error('scene has no product surface');
        downloadBlob('leadline-surface.glb', new Blob([encodeGlbSurface(surface, scene.provenance)], { type: 'model/gltf-binary' }));
      }
    } catch (error) {
      this.setNotice(`Export failed: ${error instanceof Error ? error.message : String(error)}`);
    }
  }

  private async copyShareUrl(): Promise<void> {
    const url = window.location.href;
    try {
      await navigator.clipboard.writeText(url);
      this.setNotice('Share URL copied.');
    } catch {
      window.prompt('Copy share URL', url);
    }
  }

  private openCommands(): void {
    const pinned = [...this.runs.values()].filter((run) => run.pinned && run.scene);
    const commands: CommandItem[] = [
      { id: 'run', title: 'Recompute now', hint: 'run', action: () => void this.startRecompute() },
      {
        id: 'section',
        title: this.sectionMode ? 'Cancel section input' : 'Draw cross-section',
        hint: 'two clicks',
        action: () => {
          this.sectionMode = !this.sectionMode;
          this.pendingSectionPoint = null;
          this.render();
        },
      },
      {
        id: 'pin',
        title: 'Pin active run',
        hint: 'A/B',
        action: () => {
          if (!this.activeRunId) return;
          const run = this.runs.get(this.activeRunId);
          if (run) run.pinned = true;
          this.render();
        },
      },
      {
        id: 'compare-pinned',
        title: 'Compare first two pinned runs',
        hint: 'swipe',
        action: () => {
          if (pinned.length < 2) {
            this.setNotice('Pin two completed runs first.');
            return;
          }
          this.compareEnabled = true;
          this.compareA = pinned[0]!.id;
          this.compareB = pinned[1]!.id;
          this.activeRunId = this.compareA;
          void this.prepareCompare();
          this.render();
        },
      },
      { id: 'share', title: 'Copy share URL', hint: 'link', action: () => void this.copyShareUrl() },
      { id: 'png', title: 'Export PNG figure', hint: 'caveat', action: () => void this.export('png') },
      { id: 'geojson', title: 'Export GeoJSON isobaths', hint: 'vector', action: () => void this.export('geojson') },
      { id: 'glb', title: 'Export GLB surface', hint: 'mesh', action: () => void this.export('glb') },
      {
        id: 'defaults',
        title: 'Reset parameters to schema defaults',
        hint: 'schema',
        action: () => {
          if (this.schema) this.params = schemaDefaults(this.schema);
          this.scheduleRecompute(0);
          this.render();
        },
      },
      {
        id: 'clear-compare',
        title: 'Clear A/B compare',
        hint: 'single',
        action: () => {
          this.compareEnabled = false;
          this.render();
        },
      },
    ];
    this.palette.open(commands);
  }

  async close(): Promise<void> {
    const active = this.activeRunId;
    if (active && this.runs.get(active)?.status !== 'completed') await cancelRun(this.apiBase, active).catch(() => undefined);
  }
}
