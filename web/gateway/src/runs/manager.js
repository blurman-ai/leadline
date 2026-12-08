import { EventEmitter } from 'node:events';

class StepError extends Error {
  constructor(step, response) {
    super(response?.error?.message || `worker ${step} failed`);
    this.step = step;
    this.code = response?.error?.code || 'worker_error';
  }
}

function requireOk(step, response) {
  if (!response || response.ok !== true) throw new StepError(step, response);
  return response;
}

// Run state is explicit and owned here: queued -> preparing -> solving -> exporting -> completed,
// or failed/cancelled. Progress events are SSE payloads; they never redefine the state.
export class RunManager extends EventEmitter {
  constructor({ pool, store, workerTimeoutMs }) {
    super();
    this.pool = pool;
    this.store = store;
    this.workerTimeoutMs = workerTimeoutMs;
    this.runs = new Map();
  }

  async submit(id, request) {
    const existing = this.runs.get(id);
    if (existing && existing.status !== 'failed' && existing.status !== 'cancelled') {
      return { run: existing, cached: existing.status === 'completed' };
    }
    // Failed and cancelled runs are retryable: a repeated identical request re-executes instead of
    // serving a stale terminal state. Completed runs stay content-addressed cache hits.
    const run = {
      id,
      status: 'queued',
      progress: 0,
      error: null,
      workerIndex: null,
      timingsMs: {},
      createdBy: 'compute-gateway-v1',
    };
    this.runs.set(id, run);
    if (await this.store.has(id)) {
      this._transition(run, 'completed', 100);
      return { run, cached: true };
    }
    run.promise = this._execute(run, request);
    run.promise.catch(() => {});
    return { run, cached: false };
  }

  get(id) {
    return this.runs.get(id) || null;
  }

  async waitFor(id) {
    const run = this.runs.get(id);
    if (!run) return null;
    if (run.promise) await run.promise;
    return run;
  }

  async cancel(id) {
    const run = this.runs.get(id);
    if (!run) return false;
    if (run.status === 'completed' || run.status === 'failed' || run.status === 'cancelled') return false;
    run.cancelRequested = true;
    if (run.worker) this.pool.cancelWorker(run.worker);
    this._transition(run, 'cancelled', run.progress);
    return true;
  }

  statusPayload(run) {
    return {
      id: run.id,
      status: run.status,
      progress: run.progress,
      error: run.error,
      workerIndex: run.workerIndex,
      timingsMs: run.timingsMs,
    };
  }

  _transition(run, status, progress) {
    run.status = status;
    run.progress = progress;
    this.emit('progress', this.statusPayload(run));
  }

  _checkCancelled(run) {
    if (run.cancelRequested) throw Object.assign(new Error('run cancelled'), { code: 'run_cancelled' });
  }

  async _execute(run, request) {
    const worker = this.pool.workerFor(request.chartKey);
    run.worker = worker;
    run.workerIndex = worker.index;
    try {
      this._transition(run, 'preparing', 10);
      const common = { chart: request.chart, crop: request.crop ?? null, method: request.method, params: request.params };
      const t0 = performance.now();
      const prepare = requireOk('prepare', await worker.call({
        protocol: 1,
        id: `${run.id}:prepare`,
        op: 'prepare',
        ...common,
      }, this.workerTimeoutMs));
      run.timingsMs.prepare = performance.now() - t0;
      this._checkCancelled(run);

      this._transition(run, 'solving', 45);
      const t1 = performance.now();
      const solve = requireOk('solve', await worker.call({
        protocol: 1,
        id: `${run.id}:solve`,
        op: 'solve',
        session: prepare.session,
        params: request.params,
      }, this.workerTimeoutMs));
      run.timingsMs.solve = performance.now() - t1;
      this._checkCancelled(run);

      this._transition(run, 'exporting', 80);
      const t2 = performance.now();
      const exported = requireOk('export', await worker.call({
        protocol: 1,
        id: `${run.id}:export`,
        op: 'export',
        solve: solve.solve,
      }, this.workerTimeoutMs));
      const metrics = requireOk('metrics', await worker.call({
        protocol: 1,
        id: `${run.id}:metrics`,
        op: 'metrics',
        solve: solve.solve,
      }, this.workerTimeoutMs));
      run.timingsMs.exportAndMetrics = performance.now() - t2;
      requireOk('cancel', await worker.call({ protocol: 1, id: `${run.id}:cleanup`, op: 'cancel', target: solve.solve }, this.workerTimeoutMs));
      this._checkCancelled(run);

      await this.store.write(run.id, {
        scene: exported.sceneJson || JSON.stringify(exported.scene),
        metrics: metrics.metrics,
        request,
      });
      this._transition(run, 'completed', 100);
      return run;
    } catch (error) {
      if (run.status !== 'cancelled') {
        run.error = { code: error.code || 'run_failed', message: error.message };
        this._transition(run, 'failed', run.progress);
      }
      throw error;
    }
  }
}
