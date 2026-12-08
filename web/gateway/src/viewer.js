import fs from 'node:fs/promises';
import path from 'node:path';

const maxFeedbackNoteChars = 2000;

const contentTypes = new Map([
  ['.html', 'text/html; charset=utf-8'],
  ['.js', 'text/javascript; charset=utf-8'],
  ['.mjs', 'text/javascript; charset=utf-8'],
  ['.json', 'application/json; charset=utf-8'],
  ['.css', 'text/css; charset=utf-8'],
  ['.png', 'image/png'],
  ['.jpg', 'image/jpeg'],
  ['.jpeg', 'image/jpeg'],
  ['.svg', 'image/svg+xml'],
]);

export function httpError(status, message, details = {}) {
  return Object.assign(new Error(message), { status, details });
}

function finiteNumber(value) {
  return typeof value === 'number' && Number.isFinite(value);
}

async function fileExists(file) {
  try {
    const stat = await fs.stat(file);
    return stat.isFile();
  } catch {
    return false;
  }
}

export async function readPresetManifest(config) {
  const raw = await fs.readFile(path.join(config.viewerRoot, 'presets.json'), 'utf8');
  const data = JSON.parse(raw);
  const rows = Array.isArray(data.presets) ? data.presets : [];
  const presets = [];
  for (const row of rows) {
    if (!row || typeof row !== 'object' || !row.id || !row.chart) continue;
    presets.push({
      ...row,
      available: await fileExists(path.resolve(config.repoRoot, row.chart)),
    });
  }
  return { presets };
}

function normalizeCrop(value) {
  if (!Array.isArray(value) || value.length !== 4 || value.some((entry) => !finiteNumber(entry))) {
    throw httpError(400, 'crop must be [x0,y0,x1,y1] finite numbers');
  }
  return value.map((entry) => Number(entry));
}

function validateRecomputeBody(body) {
  if (!body || typeof body !== 'object' || Array.isArray(body)) {
    throw httpError(400, 'recompute request must be a JSON object');
  }
  for (const key of ['protocol', 'id', 'op']) {
    if (Object.hasOwn(body, key)) throw httpError(400, `${key} is reserved by the worker protocol`);
  }
  if (body.params !== undefined && (typeof body.params !== 'object' || body.params === null || Array.isArray(body.params))) {
    throw httpError(400, 'params must be an object');
  }
  if (body.holdout !== undefined && !finiteNumber(body.holdout)) {
    throw httpError(400, 'holdout must be a finite number');
  }
}

export async function expandRecomputeRequest(config, body) {
  validateRecomputeBody(body);
  const out = { ...body };
  if (out.crop === null) delete out.crop;
  else if (out.crop !== undefined) out.crop = normalizeCrop(out.crop);
  if (!out.preset) return out;

  const { presets } = await readPresetManifest(config);
  const preset = presets.find((row) => row.id === out.preset);
  if (!preset) throw httpError(400, `unknown recompute preset: ${String(out.preset)}`);
  if (!preset.available) {
    throw httpError(409, `preset data missing: ${preset.id}`, { fetch: preset.fetch || '', source: preset.source || '' });
  }
  delete out.preset;
  out.chart = preset.chart;
  if (out.crop === undefined && preset.crop !== undefined) out.crop = normalizeCrop(preset.crop);
  if (!finiteNumber(out.holdout) || out.holdout <= 0) out.holdout = finiteNumber(preset.holdout) ? preset.holdout : 0;
  return out;
}

export function validFeedback(rec) {
  if (!rec || typeof rec !== 'object' || Array.isArray(rec)) return false;
  if (!Object.keys(rec).every((key) => ['x', 'y', 'depth', 'note'].includes(key))) return false;
  if (!finiteNumber(rec.x) || !finiteNumber(rec.y)) return false;
  if (rec.depth !== undefined && !finiteNumber(rec.depth)) return false;
  if (rec.note !== undefined && (typeof rec.note !== 'string' || rec.note.length > maxFeedbackNoteChars)) return false;
  return true;
}

export function cacheGet(cache, key) {
  const value = cache.get(key);
  if (value === undefined) return undefined;
  cache.delete(key);
  cache.set(key, value);
  return value;
}

export function cacheSet(cache, key, value, maxEntries) {
  if (cache.has(key)) cache.delete(key);
  cache.set(key, value);
  while (cache.size > Math.max(1, maxEntries)) cache.delete(cache.keys().next().value);
}

function staticAlias(pathname) {
  if (pathname === '/viewer') return '/viewer.html';
  if (pathname === '/gallery') return '/gallery.html';
  if (pathname === '/insert') return '/insert.html';
  if (pathname === '/steps') return '/steps.html';
  return pathname;
}

async function realStaticPath(root, pathname) {
  const decoded = decodeURIComponent(pathname);
  const rel = staticAlias(decoded).replace(/^\/+/, '');
  if (!rel || rel.split(/[\\/]/).includes('..')) return null;
  const abs = path.resolve(root, rel);
  const [realRoot, realAbs] = await Promise.all([fs.realpath(root), fs.realpath(abs).catch(() => null)]);
  if (!realAbs || (realAbs !== realRoot && !realAbs.startsWith(`${realRoot}${path.sep}`))) return null;
  return realAbs;
}

export async function serveViewerStatic(config, res, pathname, method) {
  let file;
  try {
    file = await realStaticPath(config.viewerRoot, pathname);
  } catch {
    return false;
  }
  if (!file || path.basename(file) === 'feedback.json') return false;
  const stat = await fs.stat(file).catch(() => null);
  if (!stat || !stat.isFile()) return false;
  const type = contentTypes.get(path.extname(file).toLowerCase()) || 'application/octet-stream';
  res.writeHead(200, {
    'content-type': type,
    'content-length': stat.size,
    'cache-control': 'no-store, must-revalidate',
  });
  if (method === 'HEAD') res.end();
  else res.end(await fs.readFile(file));
  return true;
}
