import assert from 'node:assert/strict';
import crypto from 'node:crypto';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { performance } from 'node:perf_hooks';

import { defaultConfig, repoRoot } from '../src/config.js';
import { startGateway } from '../src/server.js';

function percentile95(values) {
  const sorted = [...values].sort((a, b) => a - b);
  return sorted[Math.min(sorted.length - 1, Math.ceil(sorted.length * 0.95) - 1)];
}

async function exists(rel) {
  try {
    await fs.access(path.join(repoRoot, rel));
    return true;
  } catch {
    return false;
  }
}

async function fallbackCharts() {
  const source = path.join(repoRoot, 'tests/fixtures/real/enc_us5ny1cm_sub.chart');
  const text = await fs.readFile(source, 'utf8');
  const dir = await fs.mkdtemp(path.join(repoRoot, 'web/gateway/.tmp-charts-'));
  const relDir = path.relative(repoRoot, dir).replaceAll('\\', '/');
  const charts = [{ chart: 'tests/fixtures/real/enc_us5ny1cm_sub.chart', crop: null, label: 'fixture' }];
  for (const [index, origin] of [10000, 20000].entries()) {
    const name = `fixture-shifted-${index}.chart`;
    await fs.writeFile(path.join(dir, name), text.replace('META 100.0 0.0 0.0', `META 100.0 ${origin}.0 0.0`));
    charts.push({ chart: `${relDir}/${name}`, crop: null, label: `fixture-shifted-${index}` });
  }
  return { charts, portable: false };
}

async function chooseCharts() {
  const preferred = [
    {
      chart: 'data/enc/crossband/GR3CFQQK.chart',
      crop: [30810, 3652, 35810, 8652],
      label: 'GR3CFQQK crop',
    },
    {
      chart: 'data/enc/crossband/GR4APP12.chart',
      crop: [30923, 40398, 35923, 45398],
      label: 'GR4APP12 crop',
    },
    {
      chart: 'data/enc/crossband/US5BALAE.chart',
      crop: [1000, 1000, 5000, 7000],
      label: 'US5BALAE crop',
    },
  ];
  const present = [];
  for (const item of preferred) if (await exists(item.chart)) present.push(item);
  if (present.length === preferred.length) return { charts: present, portable: true };
  return fallbackCharts();
}

async function postJson(base, pathname, body) {
  const started = performance.now();
  const response = await fetch(`${base}${pathname}`, {
    method: 'POST',
    headers: { 'content-type': 'application/json' },
    body: JSON.stringify(body),
  });
  const latencyMs = performance.now() - started;
  const payload = await response.json();
  return { response, payload, latencyMs };
}

function runPayload(chart, tensionParams) {
  return {
    chart: chart.chart,
    method: 'tension',
    crop: chart.crop,
    sync: true,
    params: { tension: tensionParams },
  };
}

async function sliderSession(base, chart, sessionIndex) {
  const knobs = [
    { tensionScale: 2.35 + sessionIndex * 0.03 },
    { tensionScale: 2.65 + sessionIndex * 0.03, fcNormalWeight: 3.5 },
    { tensionScale: 2.95 + sessionIndex * 0.03, anisoGain: 1.2 },
  ];
  const out = [];
  for (const params of knobs) {
    const result = await postJson(base, '/runs', runPayload(chart, params));
    if (result.response.status !== 200 || result.payload.status !== 'completed') {
      throw new Error(`slider run failed on ${chart.label}: ${result.response.status} ${JSON.stringify(result.payload)}`);
    }
    out.push(result);
  }
  return out;
}

async function waitForRun(base, id, timeoutMs = 30000) {
  const deadline = performance.now() + timeoutMs;
  for (;;) {
    const response = await fetch(`${base}/runs/${id}`);
    const payload = await response.json();
    if (payload.status === 'completed' || payload.status === 'failed' || payload.status === 'cancelled') return payload;
    if (performance.now() > deadline) throw new Error(`timed out waiting for run ${id}`);
    await new Promise((resolve) => setTimeout(resolve, 25));
  }
}

async function readFirstSseEvent(base, id) {
  const response = await fetch(`${base}/runs/${id}`, { headers: { accept: 'text/event-stream' } });
  assert.equal(response.status, 200);
  const reader = response.body.getReader();
  const first = await reader.read();
  await reader.cancel();
  return new TextDecoder().decode(first.value);
}

async function getScene(base, id) {
  const response = await fetch(`${base}/runs/${id}/scene`);
  assert.equal(response.status, 200);
  return Buffer.from(await response.arrayBuffer());
}

async function main() {
  const selection = await chooseCharts();
  const artifactRoot = await fs.mkdtemp(path.join(os.tmpdir(), 'leadline-gateway-artifacts-test-'));
  const gateway = await startGateway(defaultConfig({
    port: 0,
    workerCount: 3,
    artifactRoot,
    workerTimeoutMs: 30000,
  }));
  const port = gateway.server.address().port;
  const base = `http://127.0.0.1:${port}`;
  try {
    const schema = await (await fetch(`${base}/schema`)).json();
    assert.equal(schema.schema_version, 1);
    const charts = await (await fetch(`${base}/charts`)).json();
    assert.ok(Array.isArray(charts.charts));

    // Warm the per-chart prepare cache before measuring slider latency, then exclude only warmup.
    for (const chart of selection.charts) {
      const warm = await postJson(base, '/runs', runPayload(chart, { tensionScale: 2.5 }));
      assert.equal(warm.payload.status, 'completed', `warmup failed on ${chart.label}`);
    }

    const sessionCharts = [
      selection.charts[0], selection.charts[1], selection.charts[2], selection.charts[0], selection.charts[1],
    ];
    const sessions = await Promise.all(sessionCharts.map((chart, index) => sliderSession(base, chart, index)));
    const latencies = sessions.flat().map((result) => result.latencyMs);
    const p95 = percentile95(latencies);

    const cacheRequest = runPayload(selection.charts[0], { tensionScale: 3.05, planCurvGain: -0.4 });
    const first = await postJson(base, '/runs', cacheRequest);
    const second = await postJson(base, '/runs', cacheRequest);
    assert.equal(first.payload.status, 'completed');
    assert.equal(second.payload.status, 'completed');
    assert.equal(first.payload.id, second.payload.id, 'identical requests must produce the same content-addressed id');
    assert.equal(second.response.headers.get('x-leadline-cache'), 'hit');
    const sceneA = await getScene(base, first.payload.id);
    const sceneB = await getScene(base, second.payload.id);
    assert.deepEqual(sceneB, sceneA, 'cached scene bytes differ');

    const asyncRun = await postJson(base, '/runs', {
      chart: 'tests/fixtures/real/enc_us5ny1cm_sub.chart',
      method: 'canonical',
      params: {},
    });
    assert.equal(asyncRun.response.status, 202);
    const asyncDone = await waitForRun(base, asyncRun.payload.id);
    assert.equal(asyncDone.status, 'completed');
    const sse = await readFirstSseEvent(base, asyncRun.payload.id);
    assert.match(sse, /event: status/);
    assert.match(sse, /"status":"completed"/);

    const workerByChart = new Map();
    for (const [index, session] of sessions.entries()) {
      for (const result of session) {
        const status = await (await fetch(`${base}/runs/${result.payload.id}`)).json();
        const label = sessionCharts[index].label;
        const seen = workerByChart.get(label) ?? new Set();
        seen.add(status.workerIndex);
        workerByChart.set(label, seen);
      }
    }
    for (const [label, workers] of workerByChart) {
      assert.equal(workers.size, 1, `chart ${label} was served by workers ${[...workers]} — affinity broken`);
    }

    const health = await (await fetch(`${base}/health`)).json();
    const restarts = health.pool.workers.reduce((sum, worker) => sum + worker.restartCount, 0);
    const summary = {
      charts: selection.charts.map((chart) => chart.label),
      usesRealCharts: selection.portable,
      requests: latencies.length,
      minMs: Math.min(...latencies),
      p95Ms: p95,
      maxMs: Math.max(...latencies),
      workerRestarts: restarts,
      cacheHit: second.response.headers.get('x-leadline-cache'),
      sceneSha256: crypto.createHash('sha256').update(sceneA).digest('hex'),
      artifactRoot,
    };
    console.log(JSON.stringify(summary, null, 2));
    assert.equal(restarts, 0, 'worker restarted during the load test');
    assert.ok(p95 < 500, `crop p95 ${p95.toFixed(1)} ms is not below 500 ms`);
  } finally {
    await gateway.close();
  }
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
