// Gate #3: reconstruct isobaths from depth-area boundaries (S-57 UOC §5.4.3, restoreDepareIsobaths) and write
// chart with filled CONTOUR blocks. On DEPARE-only cell (no DEPCNT) shows reconstruction
// yields nested isobaths fit for TIN constraints. All geometry in C++; reuse rendering.
//
// Usage: depare_contours <in.chart> <out.chart>
#include <cstdio>
#include <cstdlib>

#include "chart_reader.h"
#include "chart_writer.h"
#include "depare_contour.h"

int main(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "usage: depare_contours <in.chart> <out.chart>\n");
    return 2;
  }
  leadline::SparseChart chart = leadline::readChart(argv[1]);
  const std::size_t hadDepcnt = chart.contours.size();
  chart.contours.clear(); // the charted lines would silence the restored ones
  std::vector<leadline::Contour> rec = leadline::restoreDepareIsobaths(chart).contours;
  std::size_t segs = 0;
  for (const leadline::Contour &c : rec)
  {
    segs += c.segments.size();
  }
  chart.contours = std::move(rec); // DEPARE-only: originals empty; DEPARE/soundings/land preserved
  leadline::writeChart(chart, argv[2]);
  std::printf("depare polys=%zu -> levels=%zu segs=%zu (had %zu DEPCNT contour-groups)\n", chart.depare.size(),
              chart.contours.size(), segs, hadDepcnt);
  return 0;
}
