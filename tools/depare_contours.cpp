// Гейт #3: восстановить изобаты из границ депт-арей (S-57 UOC §5.4.3, contoursFromDepare) и записать
// чарт с заполненными CONTOUR-блоками. На DEPARE-only ячейке (нет DEPCNT) показывает, что реконструкция
// даёт вложенные изобаты, пригодные как констрейнты TIN. Вся геометрия — в C++; рендер переиспользуем.
//
// Usage: depare_contours <in.chart> <out.chart>
#include <cstdio>
#include <cstdlib>

#include "chart.h"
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
  std::vector<leadline::Contour> rec = leadline::contoursFromDepare(chart.depare);
  std::size_t segs = 0;
  for (const leadline::Contour &c : rec)
  {
    segs += c.segments.size();
  }
  chart.contours = std::move(rec); // DEPARE-only: исходные пусты; DEPARE/соундинги/суша сохраняются
  leadline::writeChart(chart, argv[2]);
  std::printf("depare polys=%zu -> levels=%zu segs=%zu (had %zu DEPCNT contour-groups)\n", chart.depare.size(),
              chart.contours.size(), segs, hadDepcnt);
  return 0;
}
