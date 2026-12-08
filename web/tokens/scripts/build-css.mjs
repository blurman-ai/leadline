import { writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { tokens } from '../src/tokens.js';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');

function cssVars(theme) {
  return [
    ['paper', theme.paper],
    ['paper-raised', theme.paperRaised],
    ['paper-sunken', theme.paperSunken],
    ['ink', theme.ink],
    ['ink-soft', theme.inkSoft],
    ['muted', theme.muted],
    ['hairline', theme.hairline],
    ['focus', theme.focus],
    ['land', theme.land],
    ['coastline', theme.coastline],
    ['contour', theme.contour],
    ['contour-label', theme.contourLabel],
    ['sounding', theme.sounding],
    ['synthetic', theme.synthetic],
    ['naive', theme.naive],
    ['truth', theme.truth],
    ['warning', theme.warning],
    ['hatch', theme.hatch],
    ['safety-contour', theme.safetyContour],
  ].map(([name, value]) => `  --ll-${name}: ${value};`).join('\n');
}

export function renderTokensCss() {
  return `/* Generated contract for the chart-table theme. Source of truth: ../src/tokens.js. */
:root {
  color-scheme: light;
${cssVars(tokens.color.light)}
  --ll-font-body: ${tokens.typography.body};
  --ll-font-sounding: ${tokens.typography.sounding};
  --ll-font-numeric: ${tokens.typography.numeric};
}

[data-ll-theme='projector'] {
  color-scheme: dark;
${cssVars(tokens.color.projector)}
}
`;
}

if (process.argv[1] === fileURLToPath(import.meta.url)) {
  writeFileSync(join(root, 'styles/tokens.css'), renderTokensCss());
}
