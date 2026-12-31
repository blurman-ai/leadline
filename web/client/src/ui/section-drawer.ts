import { rgba } from '../scene';
import type { SectionProfile } from '../section';

export interface SectionDrawerState {
  open: boolean;
  armed: boolean;
  pendingPoint: boolean;
  profile: SectionProfile | null;
  message: string;
}

function pathFor(samples: { s: number; depth: number | null }[], x: (s: number) => number, y: (depth: number) => number): string {
  let path = '';
  let pen = false;
  for (const sample of samples) {
    if (sample.depth === null || !Number.isFinite(sample.depth)) {
      pen = false;
      continue;
    }
    path += `${pen ? 'L' : 'M'}${x(sample.s).toFixed(2)},${y(sample.depth).toFixed(2)}`;
    pen = true;
  }
  return path;
}

export function renderSectionDrawer(container: HTMLElement, state: SectionDrawerState): void {
  container.innerHTML = '';
  const header = document.createElement('div');
  header.className = 'drawer-header';
  const title = document.createElement('h2');
  title.textContent = 'Cross-section';
  header.appendChild(title);
  const note = document.createElement('div');
  note.className = 'muted';
  note.textContent = state.armed
    ? state.pendingPoint
      ? 'Click the second point on the plan.'
      : 'Click the first point on the plan.'
    : state.message;
  header.appendChild(note);
  container.appendChild(header);
  if (!state.profile) {
    const empty = document.createElement('div');
    empty.className = 'empty-state';
    empty.textContent = state.armed ? 'Section input is armed.' : 'Choose “Draw section”, then click two points on the chart.';
    container.appendChild(empty);
    return;
  }

  const width = Math.max(360, container.clientWidth - 16);
  const height = 190;
  const margin = { left: 48, right: 16, top: 14, bottom: 30 };
  const profile = state.profile;
  const depths: number[] = [];
  for (const surface of profile.surfaces) {
    for (const sample of surface.samples) if (sample.depth !== null) depths.push(sample.depth);
  }
  for (const crossing of profile.contourCrossings) depths.push(crossing.level);
  const minDepth = depths.length ? Math.min(...depths) : 0;
  const maxDepth = depths.length ? Math.max(...depths) : 1;
  const span = Math.max(1e-6, maxDepth - minDepth);
  const x = (s: number) => margin.left + (s / Math.max(1e-6, profile.lengthM)) * (width - margin.left - margin.right);
  const y = (depth: number) => margin.top + ((depth - minDepth) / span) * (height - margin.top - margin.bottom);
  const svgParts: string[] = [];
  svgParts.push(`<svg class="section-svg" viewBox="0 0 ${width} ${height}" role="img" aria-label="Depth profile">`);
  svgParts.push(`<line x1="${margin.left}" x2="${width - margin.right}" y1="${height - margin.bottom}" y2="${height - margin.bottom}" class="axis"/>`);
  svgParts.push(`<line x1="${margin.left}" x2="${margin.left}" y1="${margin.top}" y2="${height - margin.bottom}" class="axis"/>`);
  svgParts.push(`<text x="8" y="${y(minDepth) + 4}" class="axis-label">${minDepth.toFixed(0)} m</text>`);
  svgParts.push(`<text x="8" y="${y(maxDepth) + 4}" class="axis-label">${maxDepth.toFixed(0)} m</text>`);
  svgParts.push(`<text x="${width - margin.right - 74}" y="${height - 9}" class="axis-label">distance ${profile.lengthM.toFixed(0)} m</text>`);

  for (const crossing of profile.contourCrossings) {
    const cx = x(crossing.s);
    svgParts.push(`<line x1="${cx}" x2="${cx}" y1="${margin.top}" y2="${height - margin.bottom}" class="contour-crossing"/>`);
    svgParts.push(`<text x="${cx + 2}" y="${margin.top + 11}" class="contour-label">${crossing.level.toFixed(0)}</text>`);
  }

  const palette = ['#16778e', '#b95f5f', '#238b67', '#40545d'];
  profile.surfaces.forEach((surface, surfaceIndex) => {
    const color = surface.color ?? palette[surfaceIndex % palette.length] ?? '#16778e';
    for (let i = 0; i + 1 < surface.samples.length; i += 1) {
      const a = surface.samples[i];
      const b = surface.samples[i + 1];
      if (!a || !b || a.depth === null || b.depth === null) continue;
      const uncertainty = Math.max(0, 1 - (a.support + b.support) / 2);
      if (uncertainty > 0.03) {
        svgParts.push(
          `<line x1="${x(a.s)}" y1="${y(a.depth)}" x2="${x(b.s)}" y2="${y(b.depth)}" class="confidence-halo" style="stroke:${color};opacity:${(uncertainty * 0.55).toFixed(3)}"/>`,
        );
      }
    }
    svgParts.push(`<path d="${pathFor(surface.samples, x, y)}" class="profile-line" style="stroke:${color}"/>`);
  });
  svgParts.push('</svg>');
  const holder = document.createElement('div');
  holder.className = 'svg-holder';
  holder.innerHTML = svgParts.join('');
  container.appendChild(holder);

  const legend = document.createElement('div');
  legend.className = 'section-legend';
  legend.textContent =
    'Depth positive down. Source contour crossings are vertical ticks. The translucent halo grows with the distance to charted depths. It has no unit and is not a ±m error bar.';
  container.appendChild(legend);
}
