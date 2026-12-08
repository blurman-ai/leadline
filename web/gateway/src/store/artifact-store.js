import crypto from 'node:crypto';
import fs from 'node:fs/promises';
import path from 'node:path';

export function sha256Hex(data) {
  return crypto.createHash('sha256').update(data).digest('hex');
}

// Content-addressed artifact store. Writes are atomic at the run-directory rename boundary, so a
// reader never observes half a scene; an existing hash is immutable and therefore byte-identical.
export class ArtifactStore {
  constructor(root) {
    this.root = root;
  }

  runDir(id) {
    if (!/^[0-9a-f]{64}$/.test(id)) throw new Error(`bad artifact id: ${id}`);
    return path.join(this.root, id.slice(0, 2), id);
  }

  async has(id) {
    try {
      await fs.access(path.join(this.runDir(id), 'scene.json'));
      return true;
    } catch {
      return false;
    }
  }

  async readScene(id) {
    return fs.readFile(path.join(this.runDir(id), 'scene.json'));
  }

  async readJson(id, name) {
    return JSON.parse(await fs.readFile(path.join(this.runDir(id), name), 'utf8'));
  }

  async write(id, { scene, metrics, request }) {
    const dir = this.runDir(id);
    if (await this.has(id)) return false;
    const tmp = `${dir}.tmp-${process.pid}`;
    await fs.rm(tmp, { recursive: true, force: true });
    await fs.mkdir(path.dirname(tmp), { recursive: true });
    await fs.mkdir(tmp, { recursive: true });
    await fs.writeFile(path.join(tmp, 'scene.json'), scene);
    await fs.writeFile(path.join(tmp, 'metrics.json'), `${JSON.stringify(metrics)}\n`);
    await fs.writeFile(path.join(tmp, 'request.json'), `${JSON.stringify(request)}\n`);
    try {
      await fs.rename(tmp, dir);
      return true;
    } catch (error) {
      await fs.rm(tmp, { recursive: true, force: true });
      if (await this.has(id)) return false;
      throw error;
    }
  }
}
