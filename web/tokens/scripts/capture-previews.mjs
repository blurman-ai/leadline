import { execFile } from 'node:child_process';
import { createReadStream, existsSync } from 'node:fs';
import { mkdir, readFile, writeFile } from 'node:fs/promises';
import http from 'node:http';
import { extname, join, normalize } from 'node:path';
import { dirname } from 'node:path';
import { fileURLToPath } from 'node:url';
import { promisify } from 'node:util';

const execFileAsync = promisify(execFile);
const packageRoot = join(dirname(fileURLToPath(import.meta.url)), '..');
const repoRoot = normalize(join(packageRoot, '..', '..'));
const generatedDir = join(packageRoot, 'preview/generated');
const defaultOutDir = join(repoRoot, 'gates/179_visual_system');
const buildDir = process.env.BUILD_DIR || join(repoRoot, 'build/debug');
const outDir = process.env.OUT_DIR || defaultOutDir;
const browser = process.env.CHROME || ['chromium', 'google-chrome', 'chromium-browser'].find((name) => existsSync(`/usr/bin/${name}`) || existsSync(`/snap/bin/${name}`));

const mime = new Map([
  ['.html', 'text/html; charset=utf-8'],
  ['.js', 'text/javascript; charset=utf-8'],
  ['.mjs', 'text/javascript; charset=utf-8'],
  ['.json', 'application/json; charset=utf-8'],
  ['.css', 'text/css; charset=utf-8'],
  ['.png', 'image/png'],
]);

function staticPath(urlPath) {
  const clean = normalize(decodeURIComponent(urlPath)).replace(/^([/\\])+/, '');
  const path = normalize(join(repoRoot, clean));
  if (!path.startsWith(repoRoot)) return null;
  return path;
}

function makeServer(sceneProvider) {
  return http.createServer((req, res) => {
    const url = new URL(req.url, 'http://127.0.0.1');
    if (url.pathname === '/tools/viewer/probe_scene.js') {
      res.writeHead(200, { 'content-type': 'text/javascript; charset=utf-8', 'cache-control': 'no-store' });
      res.end(`window.LEADLINE_PROBE=${JSON.stringify(sceneProvider())};`);
      return;
    }
    if (url.pathname === '/presets.json') {
      url.pathname = '/tools/viewer/presets.json';
    }
    const path = staticPath(url.pathname === '/' ? '/web/tokens/preview/index.html' : url.pathname);
    if (!path || !existsSync(path)) {
      res.writeHead(404);
      res.end('not found');
      return;
    }
    res.writeHead(200, { 'content-type': mime.get(extname(path)) || 'application/octet-stream', 'cache-control': 'no-store' });
    createReadStream(path).pipe(res);
  });
}

async function listen(server) {
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  return server.address().port;
}

async function run(cmd, args, options = {}) {
  return execFileAsync(cmd, args, { cwd: repoRoot, maxBuffer: 16 * 1024 * 1024, timeout: 45000, ...options });
}

async function capture(browserCmd, url, outPath) {
  await run(browserCmd, [
    '--headless=new',
    '--use-angle=swiftshader',
    '--enable-unsafe-swiftshader',
    '--disable-dev-shm-usage',
    '--hide-scrollbars',
    '--run-all-compositor-stages-before-draw',
    '--virtual-time-budget=4500',
    '--window-size=1440,1000',
    `--screenshot=${outPath}`,
    url,
  ]);
}

async function main() {
  if (!browser) throw new Error('no chromium/chrome executable found; set CHROME');
  const manifest = JSON.parse(await readFile(join(repoRoot, 'tools/viewer/presets.json'), 'utf8'));
  const presets = manifest.presets.map((row) => row.id);
  await mkdir(generatedDir, { recursive: true });
  await mkdir(outDir, { recursive: true });

  let currentScene = null;
  const server = makeServer(() => currentScene);
  const port = await listen(server);
  const shots = [];
  try {
    for (const preset of presets) {
      const jsonPath = join(generatedDir, `${preset}.json`);
      await run(join(buildDir, 'tension_viewer_recompute'), ['--preset', preset, '--out', jsonPath]);
      const payload = JSON.parse(await readFile(jsonPath, 'utf8'));
      currentScene = payload.scene;
      const base = join(outDir, `179_before_${preset}.png`);
      const after = join(outDir, `179_after_${preset}.png`);
      const afterS52 = join(outDir, `179_after_${preset}_s52.png`);
      await capture(browser, `http://127.0.0.1:${port}/tools/viewer/viewer.html`, base);
      await capture(browser, `http://127.0.0.1:${port}/web/tokens/preview/index.html?scene=./generated/${preset}.json`, after);
      await capture(browser, `http://127.0.0.1:${port}/web/tokens/preview/index.html?scene=./generated/${preset}.json&mode=s52`, afterS52);
      shots.push(base, after, afterS52);
      console.log(`captured ${preset}`);
    }
  } finally {
    server.close();
  }
  for (const shot of shots) console.log(shot);
}

main().catch((error) => {
  console.error(error);
  process.exitCode = 1;
});
