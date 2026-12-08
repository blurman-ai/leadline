import type { ChartPreset } from './types';

export const chartPresets: ChartPreset[] = [
  {
    id: 'gr3cfqqk_rc22',
    label: 'GR3CFQQK bay (H=50m)',
    chart: 'data/enc/crossband/GR3CFQQK.chart',
    crop: [30810.0, 3652.0, 35810.0, 8652.0],
    holdout: 50.0,
    source: 'https://hnhs.gr/en/product/demo-encs-s-57-2/',
  },
  {
    id: 'gr4app12_rc22',
    label: 'GR4APP12 shoal/shelf (H=50m)',
    chart: 'data/enc/crossband/GR4APP12.chart',
    crop: [30923.0, 40398.0, 35923.0, 45398.0],
    holdout: 50.0,
    source: 'https://hnhs.gr/en/product/demo-encs-s-57-2/',
  },
  {
    id: 'us5ny1cm',
    label: 'US5NY1CM harbour',
    chart: 'tests/fixtures/real/enc_us5ny1cm_sub.chart',
    holdout: 0.0,
    source: 'https://www.charts.noaa.gov/ENCs/US5NY1CM.zip',
  },
];

export function presetById(id: string | undefined): ChartPreset {
  return chartPresets.find((preset) => preset.id === id) ?? chartPresets[0]!;
}
