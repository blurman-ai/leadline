import assert from 'node:assert/strict';
import { execFile } from 'node:child_process';
import fs from 'node:fs/promises';
import os from 'node:os';
import path from 'node:path';
import { promisify } from 'node:util';

import { defaultConfig, repoRoot } from '../src/config.js';
import { WorkerProcess } from '../src/core/worker.js';
import { startGateway } from '../src/server.js';

async function writeExecutable(dir, name, text) {
  const file = path.join(dir, name);
  await fs.writeFile(file, text, { mode: 0o755 });
  return file;
}

async function makeFakeBinaries(dir) {
  const workerBin = await writeExecutable(dir, 'fake-worker.mjs', `#!/usr/bin/env node
import fs from 'node:fs';
let active = 0;
let maxActive = 0;
let calls = 0;
let buf = '';
process.stdin.on('data', (chunk) => {
  buf += chunk;
  for (;;) {
    const at = buf.indexOf('\\n');
    if (at < 0) break;
    const line = buf.slice(0, at);
    buf = buf.slice(at + 1);
    const req = JSON.parse(line);
    if (req.op === 'crash') process.exit(2);
    active += 1;
    maxActive = Math.max(maxActive, active);
    calls += 1;
    if (process.env.FAKE_WORKER_LOG) fs.appendFileSync(process.env.FAKE_WORKER_LOG, JSON.stringify(req) + '\\n');
    setTimeout(() => {
      active -= 1;
      const response = { protocol: 1, id: req.id, ok: true, maxActive };
      if (req.op === 'recompute') {
        response.recompute = {
          preset: 'fixture', label: 'fixture', maxOriginalDiffM: 0,
          metrics: { call: calls, wall_ms: 1 },
          scene: { bbox: [0, 0, 1, 1, 0, 1], stages: [], landmarks: [], surfaces: [], grids: [], layers: [] },
        };
      }
      process.stdout.write(JSON.stringify(response) + '\\n');
    }, req.slow ? 35 : 3);
  }
});
`);
  const leadlineBin = await writeExecutable(dir, 'fake-leadline.mjs', `#!/usr/bin/env node
console.log(JSON.stringify({ schema_version: 1, git_describe: 'gateway-test', groups: { tension: [] } }));
`);
  return { workerBin, leadlineBin };
}

async function postRaw(base, pathname, body) {
  const response = await fetch(`${base}${pathname}`, {
    method: 'POST',
    headers: { 'content-type': 'application/json' },
    body: typeof body === 'string' ? body : JSON.stringify(body),
  });
  return { response, text: await response.text() };
}

async function testWorkerSerializationAndFailure(dir) {
  const { workerBin } = await makeFakeBinaries(dir);
  const worker = new WorkerProcess({
    workerBin,
    cwd: repoRoot,
    memoryBytes: 4 * 1024 ** 3,
    timeoutMs: 3000,
    index: 0,
  });
  const request = (id, slow) => ({ protocol: 1, id, op: 'recompute', chart: 'unused', slow });
  const [first, second] = await Promise.all([worker.call(request('a', true)), worker.call(request('b', true))]);
  assert.equal(Math.max(first.maxActive, second.maxActive), 1, 'worker calls must be serialized');
  assert.ok(first.recomputeJson.includes('"scene"'), 'raw recompute payload was not preserved');

  await assert.rejects(worker.call({ protocol: 1, id: 'crash', op: 'crash' }), /worker 0 exited/);
  const restarted = await worker.call(request('after-crash', false));
  assert.equal(restarted.ok, true, 'worker did not respawn after failure');
  assert.ok(worker.restartCount >= 1, 'worker failure was not counted');
  worker.close();
}

async function testGatewayHttp() {
  const savedHostEnv = process.env.LEADLINE_GATEWAY_HOST;
  delete process.env.LEADLINE_GATEWAY_HOST;
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'leadline-gateway-test-'));
  const viewerRoot = path.join(dir, 'viewer');
  await fs.mkdir(viewerRoot, { recursive: true });
  const html = '<!doctype html><title>gateway test viewer</title>\n';
  await fs.writeFile(path.join(viewerRoot, 'viewer.html'), html);
  await fs.writeFile(path.join(viewerRoot, 'presets.json'), JSON.stringify({
    presets: [{
      id: 'crop-preset',
      label: 'crop preset',
      chart: 'tests/fixtures/real/enc_us5ny1cm_sub.chart',
      crop: [1.1, 2.2, 3.3, 4.4],
      holdout: 12,
    }],
  }));
  const { workerBin, leadlineBin } = await makeFakeBinaries(dir);
  const feedbackFile = path.join(dir, 'feedback.json');
  const requestLog = path.join(dir, 'worker-requests.jsonl');
  process.env.FAKE_WORKER_LOG = requestLog;
  const gateway = await startGateway({
    host: '127.0.0.1',
    port: 0,
    workerCount: 1,
    workerBin,
    leadlineBin,
    viewerRoot,
    feedbackFile,
    artifactRoot: path.join(dir, 'artifacts'),
    maxBodyBytes: 2048,
    viewerCacheEntries: 2,
    workerTimeoutMs: 3000,
  });
  const base = `http://127.0.0.1:${gateway.server.address().port}`;
  try {
    assert.equal(defaultConfig().host, '127.0.0.1', 'gateway must bind localhost by default');
    assert.equal(gateway.config.host, '127.0.0.1', 'explicit host override was not honored');

    const staticResponse = await fetch(`${base}/viewer.html`);
    assert.equal(staticResponse.status, 200);
    assert.match(staticResponse.headers.get('cache-control') || '', /no-store/);
    assert.equal(await staticResponse.text(), html);
    const presets = await (await fetch(`${base}/presets.json`)).json();
    assert.equal(presets.presets[0].available, true);

    const invalid = await postRaw(base, '/feedback', { x: 'bad', y: 2 });
    assert.equal(invalid.response.status, 400, 'invalid feedback must be rejected');
    const valid = await postRaw(base, '/feedback', { x: 1.5, y: 2.5, depth: 7, note: 'test' });
    assert.equal(valid.response.status, 200);
    assert.deepEqual(JSON.parse((await fs.readFile(feedbackFile, 'utf8')).trim()), { x: 1.5, y: 2.5, depth: 7, note: 'test' });
    const oversized = await postRaw(base, '/feedback', { x: 1, y: 2, note: 'x'.repeat(3000) });
    assert.equal(oversized.response.status, 413, 'oversized body must be rejected');

    const firstBody = { preset: 'crop-preset', params: { tensionScale: 2.5, counter: 1 } };
    const first = await postRaw(base, '/recompute', firstBody);
    assert.equal(first.response.status, 200, first.text);
    assert.equal(first.response.headers.get('x-leadline-cache'), 'miss');
    const secondBodyText = JSON.stringify({ params: { counter: 1, tensionScale: 2.5 }, preset: 'crop-preset' });
    const second = await postRaw(base, '/recompute', secondBodyText);
    assert.equal(second.response.status, 200);
    assert.equal(second.response.headers.get('x-leadline-cache'), 'hit');
    assert.equal(second.text, first.text, 'cache hit bytes differ');

    const requests = (await fs.readFile(requestLog, 'utf8')).trim().split('\n').map((line) => JSON.parse(line));
    const forwarded = requests.find((row) => row.op === 'recompute');
    assert.equal(forwarded.chart, 'tests/fixtures/real/enc_us5ny1cm_sub.chart');
    assert.deepEqual(forwarded.crop, [1.1, 2.2, 3.3, 4.4], 'preset crop was not selected and forwarded');
    assert.equal(forwarded.holdout, 12);
    assert.equal('preset' in forwarded, false);

    const reserved = await postRaw(base, '/recompute', { preset: 'crop-preset', op: 'prepare', protocol: 2, id: 'client' });
    assert.equal(reserved.response.status, 400, 'worker protocol fields must be rejected');
    assert.match(reserved.text, /reserved by the worker protocol/);

    await postRaw(base, '/recompute', { preset: 'crop-preset', params: { tensionScale: 3, counter: 1 } });
    await postRaw(base, '/recompute', { preset: 'crop-preset', params: { tensionScale: 4, counter: 1 } });
    const evicted = await postRaw(base, '/recompute', firstBody);
    assert.equal(evicted.response.headers.get('x-leadline-cache'), 'miss', 'bounded LRU did not evict the oldest entry');
    assert.notEqual(evicted.text, first.text, 'evicted recompute incorrectly replayed cached bytes');
  } finally {
    delete process.env.FAKE_WORKER_LOG;
    if (savedHostEnv === undefined) delete process.env.LEADLINE_GATEWAY_HOST;
    else process.env.LEADLINE_GATEWAY_HOST = savedHostEnv;
    await gateway.close();
  }
}

// Without a method the gateway computes what `leadline densify` writes without --method; a named method stays apart.
async function checkDefaultIsTheProductSurface(base, buildDir, dir, chart, canonicalId) {
  const iso = path.join(dir, 'product.iso');
  await promisify(execFile)(path.join(buildDir, 'leadline'), ['densify', path.join(repoRoot, chart), iso]);
  const meta = (await fs.readFile(iso, 'utf8')).match(/^META method=(\S+) params_hash=(\S+)/m);
  const run = await postRaw(base, '/runs', { chart, params: {}, sync: true });
  assert.equal(run.response.status, 200, run.text);
  const { id } = JSON.parse(run.text);
  const scene = await (await fetch(`${base}/runs/${id}/scene`)).json();
  assert.deepEqual([scene.provenance.method, scene.provenance.params_hash], [meta[1], meta[2]]);
  assert.notEqual(id, canonicalId, 'the default must not answer with the run of another method');
}

async function testRealGatewaySmoke() {
  const artifactRoot = await fs.mkdtemp(path.join(os.tmpdir(), 'leadline-gateway-smoke-artifacts-'));
  const buildDir = path.join(repoRoot, 'build/debug');
  for (const bin of ['leadline', 'leadline_service_worker']) {
    await fs.access(path.join(buildDir, bin)).catch(() => {
      throw new Error(`${bin} missing; build Debug before running gateway tests`);
    });
  }
  const gateway = await startGateway({
    host: '127.0.0.1',
    port: 0,
    workerCount: 1,
    buildDir,
    workerBin: path.join(buildDir, 'leadline_service_worker'),
    leadlineBin: path.join(buildDir, 'leadline'),
    artifactRoot,
    workerTimeoutMs: 30000,
  });
  const base = `http://127.0.0.1:${gateway.server.address().port}`;
  try {
    const viewer = await fetch(`${base}/viewer.html`);
    assert.equal(viewer.status, 200);
    assert.match(await viewer.text(), /leadline viewer/);
    const presets = await (await fetch(`${base}/presets.json`)).json();
    assert.equal(presets.presets.find((row) => row.id === 'us5ny1cm')?.available, true);

    const recompute = await postRaw(base, '/recompute', { preset: 'us5ny1cm', params: { tensionScale: 2.5 } });
    assert.equal(recompute.response.status, 200, recompute.text.slice(0, 500));
    const payload = JSON.parse(recompute.text);
    assert.deepEqual(payload.scene.surfaces.map((surface) => surface.name), ['tension/live', 'naive/base']);
    assert.equal(Number.isFinite(payload.metrics.wall_ms), true);

    const runBody = { chart: 'tests/fixtures/real/enc_us5ny1cm_sub.chart', method: 'canonical', params: {}, sync: true };
    const runA = await postRaw(base, '/runs', runBody);
    const runB = await postRaw(base, '/runs', runBody);
    assert.equal(runA.response.status, 200, runA.text);
    assert.equal(runB.response.headers.get('x-leadline-cache'), 'hit');
    const id = JSON.parse(runA.text).id;
    const sceneA = Buffer.from(await (await fetch(`${base}/runs/${id}/scene`)).arrayBuffer());
    const sceneB = Buffer.from(await (await fetch(`${base}/runs/${id}/scene`)).arrayBuffer());
    assert.deepEqual(sceneB, sceneA, 'artifact cache hit bytes differ');
    await checkDefaultIsTheProductSurface(base, buildDir, artifactRoot, runBody.chart, id);
  } finally {
    await gateway.close();
  }
}

async function main() {
  const dir = await fs.mkdtemp(path.join(os.tmpdir(), 'leadline-worker-test-'));
  await testWorkerSerializationAndFailure(dir);
  await testGatewayHttp();
  await testRealGatewaySmoke();
  console.log('gateway-test: worker serialization/failure, hardening, crop selection, LRU/cache identity, real smoke passed');
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
