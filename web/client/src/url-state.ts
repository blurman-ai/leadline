import type { ParamValues } from './types';

export interface WorkspaceUrlState {
  presetId?: string;
  method?: string;
  params?: ParamValues;
  runId?: string;
  compareA?: string;
  compareB?: string;
  swipe?: number;
  section?: boolean;
}

function encodeParams(params: ParamValues): string {
  const text = JSON.stringify(params);
  return btoa(unescape(encodeURIComponent(text))).replaceAll('+', '-').replaceAll('/', '_').replaceAll('=', '');
}

function decodeParams(text: string): ParamValues {
  const padded = text.replaceAll('-', '+').replaceAll('_', '/');
  const json = decodeURIComponent(escape(atob(padded)));
  const value = JSON.parse(json);
  if (!value || typeof value !== 'object' || Array.isArray(value)) throw new Error('params in URL must be an object');
  return value as ParamValues;
}

export function writeWorkspaceHash(state: WorkspaceUrlState): string {
  const query = new URLSearchParams();
  if (state.presetId) query.set('preset', state.presetId);
  if (state.method) query.set('method', state.method);
  if (state.params && Object.keys(state.params).length) query.set('params', encodeParams(state.params));
  if (state.runId) query.set('run', state.runId);
  if (state.compareA && state.compareB) {
    query.set('compare', `${state.compareA},${state.compareB}`);
    query.set('swipe', String(state.swipe ?? 0.5));
  }
  if (state.section) query.set('section', '1');
  return `#${query.toString()}`;
}

export function readWorkspaceHash(hash: string): WorkspaceUrlState {
  const query = new URLSearchParams(hash.startsWith('#') ? hash.slice(1) : hash);
  const out: WorkspaceUrlState = {};
  const presetId = query.get('preset');
  const method = query.get('method');
  const runId = query.get('run');
  if (presetId) out.presetId = presetId;
  if (method) out.method = method;
  if (runId && /^[0-9a-f]{64}$/.test(runId)) out.runId = runId;
  const encoded = query.get('params');
  if (encoded) {
    try {
      out.params = decodeParams(encoded);
    } catch {
    }
  }
  const compare = query.get('compare');
  if (compare) {
    const [a, b] = compare.split(',');
    if (a && b && /^[0-9a-f]{64}$/.test(a) && /^[0-9a-f]{64}$/.test(b)) {
      out.compareA = a;
      out.compareB = b;
      const swipe = Number(query.get('swipe'));
      out.swipe = Number.isFinite(swipe) ? Math.min(0.95, Math.max(0.05, swipe)) : 0.5;
    }
  }
  if (query.get('section') === '1') out.section = true;
  return out;
}
