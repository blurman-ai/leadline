import { execFile } from 'node:child_process';
import fs from 'node:fs/promises';
import http from 'node:http';
import path from 'node:path';
import { promisify } from 'node:util';

import { defaultConfig } from './config.js';
import { WorkerPool } from './core/pool.js';
import { RunManager } from './runs/manager.js';
import { ArtifactStore, sha256Hex } from './store/artifact-store.js';
import {
  cacheGet,
  cacheSet,
  expandRecomputeRequest,
  readPresetManifest,
  serveViewerStatic,
  validFeedback,
} from './viewer.js';

const execFileAsync = promisify(execFile);
const surfaceMethods = new Set(['naive', 'canonical', 'strip', 'tension']);
// The product surface, as `leadline densify` without --method; gateway-test compares the two.
const defaultSurfaceMethod = 'tension';

function sendJson(res, status, body, headers = {}) {
  const text = typeof body === 'string' ? body : JSON.stringify(body);
  res.writeHead(status, {
    'content-type': 'application/json; charset=utf-8',
    'cache-control': 'no-store',
    ...headers,
  });
  res.end(text);
}

function sendError(res, status, message, code = 'bad_request', details = {}) {
  sendJson(res, status, { error: { code, message }, ...details });
}

async function readBody(req, limit) {
  const chunks = [];
  let size = 0;
  for await (const chunk of req) {
    size += chunk.length;
    if (size > limit) throw Object.assign(new Error('request body too large'), { status: 413 });
    chunks.push(chunk);
  }
  if (size === 0) return {};
  try {
    return JSON.parse(Buffer.concat(chunks).toString('utf8'));
  } catch {
    throw Object.assign(new Error('request body must be JSON'), { status: 400 });
  }
}

async function walkCharts(root, relDir, out) {
  const abs = path.join(root, relDir);
  let entries;
  try {
    entries = await fs.readdir(abs, { withFileTypes: true });
  } catch {
    return;
  }
  for (const entry of entries) {
    const rel = path.posix.join(relDir, entry.name);
    if (entry.isDirectory()) await walkCharts(root, rel, out);
    else if (entry.isFile() && entry.name.endsWith('.chart')) out.push(rel);
  }
}

async function listCharts(config) {
  const found = [];
  for (const dir of config.chartDirs) await walkCharts(config.repoRoot, dir, found);
  found.sort();
  const charts = [];
  for (const rel of found) {
    const stat = await fs.stat(path.join(config.repoRoot, rel));
    charts.push({ id: rel, path: rel, bytes: stat.size, available: true });
  }
  return { charts };
}

function canonicalize(value) {
  if (Array.isArray(value)) return value.map(canonicalize);
  if (value && typeof value === 'object') {
    return Object.fromEntries(Object.keys(value).sort().map((key) => [key, canonicalize(value[key])]));
  }
  return value;
}

function validateRunRequest(body) {
  if (!body || typeof body !== 'object' || Array.isArray(body)) throw new Error('run request must be an object');
  if (typeof body.chart !== 'string' || body.chart.length === 0) throw new Error('chart is required');
  if (path.isAbsolute(body.chart) || body.chart.split(/[\\/]/).includes('..')) throw new Error('chart must stay inside the repository');
  const method = body.method ?? defaultSurfaceMethod;
  if (typeof method !== 'string' || !surfaceMethods.has(method)) throw new Error('method must be naive, canonical, strip, or tension');
  if (body.crop !== undefined && body.crop !== null) {
    if (!Array.isArray(body.crop) || body.crop.length !== 4 || body.crop.some((v) => !Number.isFinite(v))) {
      throw new Error('crop must be [x0,y0,x1,y1] finite numbers');
    }
  }
  if (body.params !== undefined && (typeof body.params !== 'object' || body.params === null || Array.isArray(body.params))) {
    throw new Error('params must be an object');
  }
  return {
    chart: body.chart.replaceAll('\\', '/'),
    method,
    crop: body.crop ?? null,
    params: canonicalize(body.params ?? {}),
    sync: body.sync === true || body.mode === 'sync',
  };
}

async function resolveChart(config, rel) {
  const abs = path.resolve(config.repoRoot, rel);
  if (!abs.startsWith(`${config.repoRoot}${path.sep}`)) throw new Error('chart must stay inside the repository');
  const stat = await fs.stat(abs).catch(() => null);
  if (!stat || !stat.isFile()) throw new Error(`chart not found: ${rel}`);
  return { abs, rel };
}

async function schemaJson(config, cache) {
  if (!cache.schemaPromise) {
    cache.schemaPromise = execFileAsync(config.leadlineBin, ['params', '--json'], {
      cwd: config.repoRoot,
      timeout: 5000,
      maxBuffer: 8 * 1024 * 1024,
    }).then(({ stdout }) => JSON.parse(stdout));
  }
  return cache.schemaPromise;
}

async function codeVersion(config, cache) {
  const schema = await schemaJson(config, cache);
  if (!cache.workerHashPromise) cache.workerHashPromise = fs.readFile(config.workerBin).then(sha256Hex);
  const workerSha256 = await cache.workerHashPromise;
  return { gitDescribe: schema.git_describe, workerSha256 };
}

async function runRequestContext(config, cache, input) {
  const chart = await resolveChart(config, input.chart);
  const chartHash = sha256Hex(await fs.readFile(chart.abs));
  const canonical = canonicalize({
    protocol: 1,
    sceneFormat: 'probe-json-v1',
    chart: chart.rel,
    chartSha256: chartHash,
    method: input.method,
    crop: input.crop,
    params: input.params,
    codeVersion: await codeVersion(config, cache),
  });
  const id = sha256Hex(JSON.stringify(canonical));
  return {
    id,
    request: {
      ...canonical,
      chartKey: `${chartHash}:${JSON.stringify(canonical.crop)}`,
    },
  };
}

function validateRecomputeChart(input) {
  if (typeof input.chart !== 'string' || input.chart.length === 0) throw Object.assign(new Error('chart is required'), { status: 400 });
  if (path.isAbsolute(input.chart) || input.chart.split(/[\\/]/).includes('..')) {
    throw Object.assign(new Error('chart must stay inside the repository'), { status: 400 });
  }
  input.chart = input.chart.replaceAll('\\', '/');
}

async function recomputeContext(config, cache, input) {
  const chart = await resolveChart(config, input.chart);
  const chartSha256 = sha256Hex(await fs.readFile(chart.abs));
  const canonical = canonicalize({
    endpoint: 'viewer-recompute-v1',
    chart: chart.rel,
    chartSha256,
    request: input,
    codeVersion: await codeVersion(config, cache),
  });
  return { id: sha256Hex(JSON.stringify(canonical)), chart, chartSha256 };
}

async function handleFeedback(req, res, ctx) {
  const rec = await readBody(req, ctx.config.maxBodyBytes);
  if (!validFeedback(rec)) {
    sendError(res, 400, 'feedback must be {x,y,depth?,note?} with finite numeric x/y');
    return;
  }
  const write = ctx.feedbackQueue.then(() => fs.appendFile(ctx.config.feedbackFile, `${JSON.stringify(rec)}\n`, 'utf8'));
  ctx.feedbackQueue = write.catch(() => {});
  try {
    await write;
  } catch (error) {
    sendError(res, 500, `feedback write failed: ${error.message}`, 'feedback_write_failed');
    return;
  }
  sendJson(res, 200, { ok: true });
}

function recomputeWorkerStatus(error) {
  if (error.code === 'worker_timeout') return 504;
  if (error.code === 'worker_missing') return 503;
  return 502;
}

async function handleRecompute(req, res, ctx) {
  let input;
  try {
    input = await expandRecomputeRequest(ctx.config, await readBody(req, ctx.config.maxBodyBytes));
    validateRecomputeChart(input);
  } catch (error) {
    sendError(res, error.status || 400, error.message, 'bad_recompute_request', error.details || {});
    return;
  }
  let context;
  try {
    context = await recomputeContext(ctx.config, ctx.cache, input);
  } catch (error) {
    sendError(res, 400, error.message, 'bad_recompute_request');
    return;
  }
  const hit = cacheGet(ctx.recomputeCache, context.id);
  if (hit !== undefined) {
    sendJson(res, 200, hit, { 'x-leadline-cache': 'hit' });
    return;
  }
  const chartKey = `${context.chartSha256}:${JSON.stringify(input.crop ?? null)}`;
  const worker = ctx.pool.workerFor(chartKey);
  let response;
  try {
    response = await worker.call({ ...input, protocol: 1, id: `recompute:${context.id}`, op: 'recompute' }, ctx.config.workerTimeoutMs);
  } catch (error) {
    sendError(res, recomputeWorkerStatus(error), error.message, error.code || 'worker_error');
    return;
  }
  if (!response || response.ok !== true) {
    const workerError = response?.error || {};
    sendError(res, 422, workerError.message || 'recompute failed', workerError.code || 'recompute_failed');
    return;
  }
  if (typeof response.recomputeJson !== 'string') {
    sendError(res, 502, 'worker returned no recompute payload', 'worker_bad_response');
    return;
  }
  cacheSet(ctx.recomputeCache, context.id, response.recomputeJson, ctx.config.viewerCacheEntries);
  sendJson(res, 200, response.recomputeJson, { 'x-leadline-cache': 'miss' });
}

function writeSse(req, res, manager, run) {
  res.writeHead(200, {
    'content-type': 'text/event-stream; charset=utf-8',
    'cache-control': 'no-store',
    connection: 'keep-alive',
  });
  const write = (payload) => {
    res.write(`event: status\ndata: ${JSON.stringify(payload)}\n\n`);
  };
  write(manager.statusPayload(run));
  const listener = (payload) => {
    if (payload.id === run.id) write(payload);
  };
  manager.on('progress', listener);
  const heartbeat = setInterval(() => res.write(': heartbeat\n\n'), 15000);
  req.on('close', () => {
    clearInterval(heartbeat);
    manager.off('progress', listener);
  });
}

async function handlePostRun(req, res, ctx, body) {
  let input;
  try {
    input = validateRunRequest(body);
  } catch (error) {
    sendError(res, 400, error.message);
    return;
  }
  let context;
  try {
    context = await runRequestContext(ctx.config, ctx.cache, input);
  } catch (error) {
    sendError(res, error.code === 'ENOENT' ? 404 : 400, error.message);
    return;
  }
  const { run, cached } = await ctx.manager.submit(context.id, context.request);
  const response = () => ({
    id: run.id,
    status: run.status,
    progress: run.progress,
    scene: `/runs/${run.id}/scene`,
    events: `/runs/${run.id}`,
    cached,
  });
  if (!input.sync) {
    sendJson(res, cached ? 200 : 202, response(), { 'x-leadline-cache': cached ? 'hit' : 'miss' });
    return;
  }
  try {
    await ctx.manager.waitFor(run.id);
  } catch {
    // The run object carries the state-owned error below.
  }
  if (run.status === 'completed') {
    sendJson(res, 200, response(), { 'x-leadline-cache': cached ? 'hit' : 'miss' });
  } else {
    sendJson(res, run.status === 'cancelled' ? 409 : 502, { ...response(), error: run.error });
  }
}

async function routeRequest(req, res, ctx) {
  const url = new URL(req.url, 'http://localhost');
  const pathname = url.pathname;
  if (req.method === 'GET' && pathname === '/') {
    sendJson(res, 200, {
      service: 'leadline-compute-gateway',
      protocol: 1,
      advisory: 'Synthetic depth is an advisory reconstruction for simulation and appraisal, never authoritative navigation depth.',
      endpoints: ['/charts', '/schema', '/presets.json', '/recompute', '/feedback', '/runs', '/runs/{id}', '/runs/{id}/scene', '/health', '/viewer.html'],
    });
    return;
  }
  if (req.method === 'GET' && pathname === '/health') {
    sendJson(res, 200, { status: 'ok', pool: ctx.pool.stats() });
    return;
  }
  if (req.method === 'GET' && pathname === '/charts') {
    sendJson(res, 200, await listCharts(ctx.config));
    return;
  }
  if (req.method === 'GET' && pathname === '/schema') {
    try {
      sendJson(res, 200, await schemaJson(ctx.config, ctx.cache));
    } catch (error) {
      sendError(res, 503, `parameter schema unavailable: ${error.message}`, 'schema_unavailable');
    }
    return;
  }
  if (req.method === 'GET' && pathname === '/presets.json') {
    try {
      sendJson(res, 200, await readPresetManifest(ctx.config));
    } catch (error) {
      sendError(res, 500, `bad presets manifest: ${error.message}`, 'bad_presets_manifest');
    }
    return;
  }
  if (req.method === 'POST' && pathname === '/feedback') {
    await handleFeedback(req, res, ctx);
    return;
  }
  if (req.method === 'POST' && pathname === '/recompute') {
    await handleRecompute(req, res, ctx);
    return;
  }
  if (req.method === 'POST' && pathname === '/runs') {
    await handlePostRun(req, res, ctx, await readBody(req, ctx.config.maxBodyBytes));
    return;
  }
  const runMatch = pathname.match(/^\/runs\/([0-9a-f]{64})(\/scene|\/cancel)?$/);
  if (runMatch) {
    const [, id, suffix] = runMatch;
    const run = ctx.manager.get(id);
    if (!suffix && req.method === 'GET') {
      if (!run) {
        sendError(res, 404, 'run not found', 'run_not_found');
        return;
      }
      if ((req.headers.accept || '').includes('text/event-stream')) writeSse(req, res, ctx.manager, run);
      else sendJson(res, 200, ctx.manager.statusPayload(run));
      return;
    }
    if (suffix === '/scene' && req.method === 'GET') {
      try {
        const scene = await ctx.store.readScene(id);
        res.writeHead(200, { 'content-type': 'application/json; charset=utf-8', 'cache-control': 'public, immutable' });
        res.end(scene);
      } catch {
        sendError(res, run ? 409 : 404, run ? 'run scene is not complete' : 'run not found', 'scene_unavailable');
      }
      return;
    }
    if (suffix === '/cancel' && req.method === 'POST') {
      const cancelled = await ctx.manager.cancel(id);
      sendJson(res, cancelled ? 200 : 409, { id, cancelled });
      return;
    }
  }
  if ((req.method === 'GET' || req.method === 'HEAD') && await serveViewerStatic(ctx.config, res, pathname, req.method)) {
    return;
  }
  sendError(res, 404, 'not found', 'not_found');
}

export async function startGateway(overrides = {}) {
  const config = { ...defaultConfig(), ...overrides };
  const store = new ArtifactStore(config.artifactRoot);
  const pool = new WorkerPool({
    size: config.workerCount,
    workerBin: config.workerBin,
    cwd: config.repoRoot,
    memoryBytes: config.workerMemoryBytes,
    timeoutMs: config.workerTimeoutMs,
  });
  const manager = new RunManager({ pool, store, workerTimeoutMs: config.workerTimeoutMs });
  const ctx = { config, store, pool, manager, cache: {}, recomputeCache: new Map(), feedbackQueue: Promise.resolve() };
  const server = http.createServer((req, res) => {
    routeRequest(req, res, ctx).catch((error) => {
      sendError(res, error.status || 500, error.message || 'internal gateway error', error.code || 'gateway_error');
    });
  });
  await new Promise((resolve, reject) => {
    server.once('error', reject);
    server.listen(config.port, config.host, resolve);
  });
  return {
    config,
    server,
    pool,
    manager,
    store,
    close: async () => {
      pool.close();
      await new Promise((resolve) => server.close(resolve));
    },
  };
}
