// #6: вертикальный разрез дна (cross-section) — глубина TIN вдоль мировой линии (x1,y1)->(x2,y2).
// Картинку рисует tools/render_section.py. Вся геометрия — в C++ (sampleDepth по TIN); питон только
// читает CSV и рисует. Канал даёт V-провал, хребет — горб; так автор глазами проверяет классификацию.
//
// Usage: section_profile <chart> <x1> <y1> <x2> <y2> <out.csv> [n=200]
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <optional>

#include "chart.h"
#include "interpolate/sample.h"
#include "stage4.h"

int main(int argc, char **argv)
{
  if (argc < 7)
  {
    std::fprintf(stderr, "usage: section_profile <chart> <x1> <y1> <x2> <y2> <out.csv> [n=200]\n");
    return 2;
  }
  const leadline::Stage4Mesh mesh = leadline::buildMeshFromChart(leadline::readChart(argv[1]));
  const double x1 = std::atof(argv[2]), y1 = std::atof(argv[3]), x2 = std::atof(argv[4]), y2 = std::atof(argv[5]);
  const int n = (argc >= 8) ? std::atoi(argv[7]) : 200;
  std::FILE *f = std::fopen(argv[6], "w");
  if (f == nullptr)
  {
    std::fprintf(stderr, "cannot write %s\n", argv[6]);
    return 1;
  }
  std::fprintf(f, "dist_m,depth_m,wx,wy\n");
  const double dx = x2 - x1, dy = y2 - y1, len = std::hypot(dx, dy);
  int hit = 0;
  for (int i = 0; i <= n; ++i)
  {
    const double t = static_cast<double>(i) / n;
    const double wx = x1 + t * dx, wy = y1 + t * dy;
    const std::optional<double> z = leadline::sampleDepth(mesh.tin, mesh.dcel, mesh.quant.toGrid(wx, wy), 0);
    if (z)
    {
      std::fprintf(f, "%.3f,%.4f,%.2f,%.2f\n", t * len, *z, wx, wy);
      ++hit;
    }
  }
  std::fclose(f);
  std::printf("wrote %s: %d/%d samples on-mesh along %.1f m\n", argv[6], hit, n + 1, len);
  return 0;
}
