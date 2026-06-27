// Parity test (106): JS profile (sampleProfile over naive display mesh) must match C++ golden
// (sampleDepth over base TIN) on same A,B,N — otherwise section "computes its own". Launch:
//   node profile_parity_test.mjs <galleryDir> <cell>
// Returns nonzero code on mismatch. Reuses SAME sampleProfile as interactive viewer.
import { readFileSync } from 'node:fs';
import { sampleProfile } from './profile_sample.js';

const [dir, cell] = process.argv.slice(2);
if (!dir || !cell) { console.error('usage: node profile_parity_test.mjs <galleryDir> <cell>'); process.exit(2); }

const DEPTH_TOL = 0.05; // m: P1-continuous, deviation only from C++ query quantization (<0.5 cell)
const MIN_MATCH = 0.97; // fraction of golden samples that have matching JS sample (mesh boundary may diverge)

// Load cell JS (window.LEADLINE_GALLERY["cell"]={...}) into local fake window.
const window = { LEADLINE_GALLERY: {} };
const fn = new Function('window', readFileSync(`${dir}/gallery/${cell}.js`, 'utf8'));
fn(window);
const P = window.LEADLINE_GALLERY[cell];
const surf = (P.surfaces || []).find((s) => s.name === 'surface/naive') || P.surfaces[0];
if (!surf) { console.error('no naive surface found'); process.exit(1); }

// Parse golden: A x y / B x y / N n / dist,depth,wx,wy
const lines = readFileSync(`${dir}/gallery/${cell}.section.txt`, 'utf8').trim().split('\n');
const A = lines[0].split(' ').slice(1).map(Number);
const B = lines[1].split(' ').slice(1).map(Number);
const N = Number(lines[2].split(' ')[1]);
const golden = lines.slice(4).map((l) => { const [d, z, wx, wy] = l.split(',').map(Number); return { d, z, wx, wy }; });

const js = sampleProfile(surf, A[0], A[1], B[0], B[1], N);
const key = (wx, wy) => `${wx.toFixed(3)},${wy.toFixed(3)}`;
const jsMap = new Map(js.map((s) => [key(s.wx, s.wy), s.depth]));

let matched = 0, maxErr = 0;
for (const g of golden) {
  const z = jsMap.get(key(g.wx, g.wy));
  if (z === undefined) continue;
  matched++;
  maxErr = Math.max(maxErr, Math.abs(z - g.z));
}
const frac = golden.length ? matched / golden.length : 0;
console.log(`cell=${cell} golden=${golden.length} js=${js.length} matched=${matched} (${(frac * 100).toFixed(1)}%) maxErr=${maxErr.toFixed(5)} m`);

if (golden.length < 10) { console.error('FAIL: profile nearly empty — A->B did not hit seabed'); process.exit(1); }
if (frac < MIN_MATCH) { console.error(`FAIL: matched only ${(frac * 100).toFixed(1)}% < ${MIN_MATCH * 100}%`); process.exit(1); }
if (maxErr > DEPTH_TOL) { console.error(`FAIL: maxErr ${maxErr.toFixed(4)} > tol ${DEPTH_TOL}`); process.exit(1); }
console.log('OK: JS profile matched C++ golden');
