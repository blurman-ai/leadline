import os from 'node:os';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const gatewayDir = path.dirname(fileURLToPath(new URL('../package.json', import.meta.url)));
export const repoRoot = path.resolve(gatewayDir, '..', '..');

function integerEnv(name, fallback, minimum) {
  const value = Number.parseInt(process.env[name] || '', 10);
  return Number.isFinite(value) && value >= minimum ? value : fallback;
}

export function defaultConfig(overrides = {}) {
  const buildDir = path.resolve(repoRoot, process.env.LEADLINE_BUILD_DIR || 'build/debug');
  return {
    repoRoot,
    buildDir,
    host: process.env.LEADLINE_GATEWAY_HOST || '127.0.0.1',
    port: integerEnv('LEADLINE_GATEWAY_PORT', 8780, 1),
    workerBin: path.join(buildDir, 'leadline_service_worker'),
    leadlineBin: path.join(buildDir, 'leadline'),
    workerCount: integerEnv('LEADLINE_WORKERS', 2, 1),
    workerMemoryBytes: integerEnv('LEADLINE_WORKER_RLIMIT_AS_BYTES', 4 * 1024 ** 3, 128 * 1024 ** 2),
    workerTimeoutMs: integerEnv('LEADLINE_WORKER_TIMEOUT_MS', 30_000, 100),
    artifactRoot: process.env.LEADLINE_ARTIFACT_DIR || path.join(os.tmpdir(), 'leadline-gateway-artifacts'),
    maxBodyBytes: 256 * 1024,
    viewerRoot: path.join(repoRoot, 'tools', 'viewer'),
    feedbackFile: process.env.LEADLINE_VIEWER_FEEDBACK || path.join(repoRoot, 'tools', 'viewer', 'feedback.json'),
    viewerCacheEntries: integerEnv('LEADLINE_VIEWER_CACHE_ENTRIES', 16, 1),
    chartDirs: ['tests/fixtures/real', 'data/enc/crossband'],
    ...overrides,
  };
}
