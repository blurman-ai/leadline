// Паритет-тест (106): JS-профиль (sampleProfile по наив-дисплей-мешу) должен совпасть с C++ golden
// (sampleDepth по базовому TIN) на тех же A,B,N — иначе разрез «считает своё». Запуск:
//   node profile_parity_test.mjs <galleryDir> <cell>
// Возвращает ненулевой код при расхождении. Реюз ТОГО ЖЕ sampleProfile, что и интерактивный вьювер.
import { readFileSync } from 'node:fs';
import { sampleProfile } from './profile_sample.js';

const [dir, cell] = process.argv.slice(2);
if (!dir || !cell) { console.error('usage: node profile_parity_test.mjs <galleryDir> <cell>'); process.exit(2); }

const DEPTH_TOL = 0.05; // м: P1-непрерывна, расхождение только от квантизации запроса в C++ (<0.5 клетки)
const MIN_MATCH = 0.97; // доля golden-проб, у которых есть совпадающая JS-проба (граница меша может разойтись)

// Загрузить cell JS (window.LEADLINE_GALLERY["cell"]={...}) в локальный фейковый window.
const window = { LEADLINE_GALLERY: {} };
const fn = new Function('window', readFileSync(`${dir}/gallery/${cell}.js`, 'utf8'));
fn(window);
const P = window.LEADLINE_GALLERY[cell];
const surf = (P.surfaces || []).find((s) => s.name === 'поверхность/наив') || P.surfaces[0];
if (!surf) { console.error('нет наив-поверхности'); process.exit(1); }

// Разобрать golden: A x y / B x y / N n / dist,depth,wx,wy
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
console.log(`cell=${cell} golden=${golden.length} js=${js.length} matched=${matched} (${(frac * 100).toFixed(1)}%) maxErr=${maxErr.toFixed(5)} м`);

if (golden.length < 10) { console.error('FAIL: профиль почти пуст — A->B не попал в дно'); process.exit(1); }
if (frac < MIN_MATCH) { console.error(`FAIL: совпало лишь ${(frac * 100).toFixed(1)}% < ${MIN_MATCH * 100}%`); process.exit(1); }
if (maxErr > DEPTH_TOL) { console.error(`FAIL: maxErr ${maxErr.toFixed(4)} > tol ${DEPTH_TOL}`); process.exit(1); }
console.log('OK: JS-профиль совпал с C++ golden');
