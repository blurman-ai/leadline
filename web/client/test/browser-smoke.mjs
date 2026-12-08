import { chromium } from 'playwright-core';
import fs from 'node:fs';

const url = process.env.LEADLINE_CLIENT_URL ?? 'http://127.0.0.1:5178/';
const executablePath = process.env.CHROMIUM ?? ['/snap/bin/chromium', '/usr/bin/chromium-browser', '/usr/bin/google-chrome'].find((path) => fs.existsSync(path));
if (!executablePath) throw new Error('Chromium executable not found; set CHROMIUM');

const browser = await chromium.launch({ headless: true, executablePath, args: ['--no-sandbox', '--disable-dev-shm-usage'] });
const page = await browser.newPage({ viewport: { width: 1280, height: 850 } });
const pageErrors = [];
page.on('pageerror', (error) => pageErrors.push(error.message));
await page.goto(url, { waitUntil: 'networkidle', timeout: 20000 });
await page.waitForFunction(() => /completed|failed/.test(document.querySelector('.run-status')?.textContent ?? ''), null, { timeout: 20000 });
await page.waitForTimeout(1000);
const state = await page.evaluate(() => ({
  status: document.querySelector('.run-status')?.textContent ?? '',
  layers: document.querySelectorAll('.layer-list .check-row').length,
  canvases: [...document.querySelectorAll('canvas')].filter((canvas) => canvas.width > 8 && canvas.height > 8).length,
  slice: document.querySelector('.slice-value')?.textContent ?? '',
  inspectorSelects: document.querySelectorAll('.inspector-panel select').length,
  gatewayErrors: [...document.querySelectorAll('.error-card')].map((node) => node.textContent),
}));
const failures = [];
if (!state.status.startsWith('completed')) failures.push(`unexpected run status: ${state.status}`);
if (state.layers < 4) failures.push(`too few layer rows: ${state.layers}`);
if (state.canvases < 2) failures.push(`too few live canvases: ${state.canvases}`);
if (!state.slice.includes('Depth slice')) failures.push('depth-slice control missing');
if (state.inspectorSelects < 2) failures.push('preset/method selectors missing');
if (state.gatewayErrors.length) failures.push(`gateway errors shown: ${state.gatewayErrors.join('; ')}`);
if (pageErrors.length) failures.push(`page errors: ${pageErrors.join('; ')}`);
console.log(JSON.stringify({ url, state, pageErrors, failures }, null, 2));
await browser.close();
if (failures.length) process.exit(1);
