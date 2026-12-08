import { WorkerProcess } from './worker.js';

// Fixed-size process pool. Chart affinity keeps a chart's prepared mesh on the same worker, which is
// what makes parameter tweaks cache hits instead of full CDT/ODT rebuilds.
export class WorkerPool {
  constructor({ size, workerBin, cwd, memoryBytes, timeoutMs }) {
    this.workers = Array.from({ length: size }, (_, index) => new WorkerProcess({
      workerBin,
      cwd,
      memoryBytes,
      timeoutMs,
      index,
    }));
    this.affinity = new Map();
  }

  workerFor(chartKey) {
    const existing = this.affinity.get(chartKey);
    if (existing !== undefined) return this.workers[existing];
    let chosen = this.workers[0];
    for (const worker of this.workers) {
      if (worker.queueLength < chosen.queueLength) chosen = worker;
    }
    this.affinity.set(chartKey, chosen.index);
    if (this.affinity.size > this.workers.length * 16) {
      const first = this.affinity.keys().next().value;
      this.affinity.delete(first);
    }
    return chosen;
  }

  cancelWorker(worker) {
    worker.terminate(new Error(`cancelled on worker ${worker.index}`));
    for (const [chartKey, index] of this.affinity) {
      if (index === worker.index) this.affinity.delete(chartKey);
    }
  }

  stats() {
    return {
      size: this.workers.length,
      workers: this.workers.map((worker) => ({
        index: worker.index,
        pid: worker.pid,
        queueLength: worker.queueLength,
        restartCount: worker.restartCount,
      })),
    };
  }

  close() {
    for (const worker of this.workers) worker.close();
  }
}
