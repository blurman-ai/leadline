// Плотность вершин изобат (063-смежное): медианная длина ребра контура по уровням глубины.
// Сравнить синтетику из демо (marching squares по аналитическому дну → вершина в КАЖДОЙ ячейке,
// контуры неестественно плотные) с реальными ENC-чартами (изобаты генерализованы под масштаб карты).
// Без аргумента — строит чарт из аналитического дна (как демо); с аргументом — readChart реального.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "chart.h"
#include "contour_extract.h"
#include "quantizer.h"
#include "seabed.h"
#include "truth_field.h"

using namespace leadline;

namespace
{

double median(std::vector<double> &v)
{
  if (v.empty())
  {
    return 0.0;
  }
  std::sort(v.begin(), v.end());
  const std::size_t m = v.size() / 2;
  return v.size() % 2 ? v[m] : 0.5 * (v[m - 1] + v[m]);
}

double quantile(const std::vector<double> &sorted, double q)
{
  if (sorted.empty())
  {
    return 0.0;
  }
  return sorted[static_cast<std::size_t>(q * static_cast<double>(sorted.size() - 1))];
}

// Длины ненулевых отрезков контура в метрах (grid/scale).
std::vector<double> segLenMeters(const Contour &c, double scale)
{
  std::vector<double> len;
  for (const Segment &s : c.segments)
  {
    const double dx = static_cast<double>(s.b.x - s.a.x);
    const double dy = static_cast<double>(s.b.y - s.a.y);
    const double d = std::hypot(dx, dy) / scale;
    if (d > 0.0)
    {
      len.push_back(d);
    }
  }
  return len;
}

void reportChart(const SparseChart &chart, const char *label)
{
  std::printf("=== %s  (scale=%.3g units/m, %zu contours) ===\n", label, chart.scale, chart.contours.size());
  std::printf("  level(m)   nSeg   median(m)   p25    p75     min     max\n");
  for (const Contour &c : chart.contours)
  {
    std::vector<double> len = segLenMeters(c, chart.scale);
    const double med = median(len); // median() сортирует len in-place
    std::printf("  %7.2f  %6zu   %8.2f  %6.2f %6.2f  %6.2f  %7.2f\n", c.level, len.size(), med, quantile(len, 0.25),
                quantile(len, 0.75), len.empty() ? 0.0 : len.front(), len.empty() ? 0.0 : len.back());
  }
}

} // namespace

int main(int argc, char **argv)
{
  if (argc >= 2 && std::string(argv[1]).find(".chart") != std::string::npos)
  {
    reportChart(readChart(argv[1]), argv[1]);
    return 0;
  }
  // Без .chart-файла: синтетика демо. Необязательный аргумент — знаменатель масштаба для
  // Douglas-Peucker генерализации (086); без него — переплотнённый сырой marching-squares.
  const GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const TruthField truth = sampleSeabed(SeabedParams{}, spec);
  const Quantizer quant(1000.0, 0.0, 0.0);
  ChartBuildOptions opts;
  opts.soundingStep = 10;
  if (argc >= 2)
  {
    opts.targetScaleDenom = std::atof(argv[1]);
    reportChart(buildSparseChart(truth, quant, opts), "ANALYTIC DEMO (generalized)");
    return 0;
  }
  reportChart(buildSparseChart(truth, quant, opts), "ANALYTIC DEMO (marching squares)");
  return 0;
}
