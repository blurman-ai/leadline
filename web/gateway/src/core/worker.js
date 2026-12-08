import { spawn } from 'node:child_process';
import fs from 'node:fs';

export class WorkerError extends Error {
  constructor(message, code = 'worker_error') {
    super(message);
    this.code = code;
  }
}

// One newline-framed JSON worker. Calls are serialized because protocol v1 is synchronous inside
// the worker; concurrency belongs to the pool, not to hidden threads in this bridge.
// Export scenes dominate the bridge cost (about a megabyte per crop). Parse the small envelope but
// keep the nested scene as the worker's exact raw JSON slice; parsing and re-serializing it in the
// gateway would serialize the event loop without adding information or validation.
function parseWorkerLine(line, op) {
  const rawField = op === 'export' ? ['scene', 'sceneJson'] : op === 'recompute' ? ['recompute', 'recomputeJson'] : null;
  if (!rawField) return JSON.parse(line);
  const marker = `"${rawField[0]}":`;
  const at = line.indexOf(marker);
  if (at < 0 || !line.endsWith('}')) return JSON.parse(line);
  const valueStart = at + marker.length;
  if (line[valueStart] !== '{') return JSON.parse(line);
  const envelope = JSON.parse(`${line.slice(0, at)}${marker}null}`);
  envelope[rawField[1]] = line.slice(valueStart, -1);
  return envelope;
}

export class WorkerProcess {
  constructor({ workerBin, cwd, memoryBytes, timeoutMs, index }) {
    this.workerBin = workerBin;
    this.cwd = cwd;
    this.memoryBytes = memoryBytes;
    this.timeoutMs = timeoutMs;
    this.index = index;
    this.process = null;
    this.queue = [];
    this.active = null;
    this.stdoutBuffer = '';
    this.stderrTail = '';
    this.restartCount = 0;
    this.maxResponseBytes = 256 * 1024 * 1024;
  }

  get queueLength() {
    return this.queue.length + (this.active ? 1 : 0);
  }

  get pid() {
    return this.process && this.process.exitCode === null ? this.process.pid : null;
  }

  call(payload, timeoutMs = this.timeoutMs) {
    return new Promise((resolve, reject) => {
      this.queue.push({ payload, resolve, reject, timeoutMs, timer: null });
      this._pump();
    });
  }

  terminate(reason) {
    const error = reason instanceof Error ? reason : new WorkerError(String(reason), 'worker_cancelled');
    if (this.process && this.process.exitCode === null) {
      this.process.kill('SIGKILL');
    }
    this._failAll(error);
    this.process = null;
  }

  close() {
    this.terminate(new WorkerError('gateway shutdown', 'worker_shutdown'));
  }

  _ensureStarted() {
    if (this.process && this.process.exitCode === null) return;
    if (!fs.existsSync(this.workerBin)) {
      throw new WorkerError(`missing service worker binary: ${this.workerBin}`, 'worker_missing');
    }
    const args = [`--as=${this.memoryBytes}`, '--', this.workerBin];
    this.process = spawn('prlimit', args, {
      cwd: this.cwd,
      stdio: ['pipe', 'pipe', 'pipe'],
    });
    this.stdoutBuffer = '';
    this.process.stdout.setEncoding('utf8');
    this.process.stderr.setEncoding('utf8');
    this.process.stdout.on('data', (chunk) => this._onStdout(chunk));
    this.process.stderr.on('data', (chunk) => this._onStderr(chunk));
    this.process.once('error', (error) => this._onExit(error));
    this.process.once('exit', (code, signal) => {
      this._onExit(new WorkerError(`worker ${this.index} exited code=${code} signal=${signal}; ${this.stderrTail}`, 'worker_crashed'));
    });
  }

  _pump() {
    if (this.active || this.queue.length === 0) return;
    const item = this.queue.shift();
    try {
      this._ensureStarted();
    } catch (error) {
      item.reject(error);
      setImmediate(() => this._pump());
      return;
    }
    this.active = item;
    item.timer = setTimeout(() => {
      this.terminate(new WorkerError(`worker ${this.index} timed out after ${item.timeoutMs} ms`, 'worker_timeout'));
    }, item.timeoutMs);
    this.process.stdin.write(`${JSON.stringify(item.payload)}\n`);
  }

  _onStdout(chunk) {
    this.stdoutBuffer += chunk;
    if (this.stdoutBuffer.length > this.maxResponseBytes) {
      this.terminate(new WorkerError(`worker ${this.index} exceeded response size limit`, 'worker_response_too_large'));
      return;
    }
    for (;;) {
      const end = this.stdoutBuffer.indexOf('\n');
      if (end < 0) return;
      const line = this.stdoutBuffer.slice(0, end);
      this.stdoutBuffer = this.stdoutBuffer.slice(end + 1);
      this._finishActive(line);
    }
  }

  _finishActive(line) {
    const item = this.active;
    this.active = null;
    if (!item) return;
    clearTimeout(item.timer);
    try {
      item.resolve(parseWorkerLine(line, item.payload.op));
    } catch (error) {
      item.reject(new WorkerError(`bad worker JSON response: ${error.message}`, 'worker_bad_response'));
    }
    setImmediate(() => this._pump());
  }

  _onStderr(chunk) {
    this.stderrTail = `${this.stderrTail}${chunk}`.slice(-4000);
  }

  _onExit(error) {
    if (!this.process) return;
    this.restartCount += 1;
    this.process = null;
    this._failAll(error instanceof Error ? error : new Error(String(error)));
  }

  _failAll(error) {
    if (this.active) {
      clearTimeout(this.active.timer);
      this.active.reject(error);
      this.active = null;
    }
    for (const item of this.queue.splice(0)) item.reject(error);
  }
}
