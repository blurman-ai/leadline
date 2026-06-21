// Минимальная демонстрация сглаживания: квадрат 10 м, одна диагональ на высоте 5 м, другая 7 м,
// вершинные нормали вертикальные (нулевой градиент). Сэмплит исходную P1-триангуляцию (naive) и
// сглаженную Clough-Tocher на сетке; пишет "x y znaive zct" в stdout. Логика — C++; рисует Python.
#include <array>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "cdt.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/sample.h"
#include "tin_field.h"

using namespace leadline;

int main()
{
  // Квадрат 10 м в grid-единицах (100/м → 0..1000). Вершины A B C D по кругу.
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}}; // ABC (y≤x) и ACD (y≥x); общая диагональ A-C
  // Диагональ A-C = 5 м (A=C=5), диагональ B-D = 7 м (B=D=7).
  std::vector<double> depth = {5.0, 7.0, 5.0, 7.0};
  const TinField tin = buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
  const std::vector<std::array<double, 2>> vg(4, {0.0, 0.0}); // вертикальные нормали → нулевой градиент

  const int n = 80;
  std::printf("# x_m y_m znaive zct\n");
  for (int iy = 0; iy <= n; ++iy)
  {
    for (int ix = 0; ix <= n; ++ix)
    {
      const std::int64_t x = static_cast<std::int64_t>((1000.0 * ix) / n);
      const std::int64_t y = static_cast<std::int64_t>((1000.0 * iy) / n);
      const Point q{x, y};
      const int face = (y <= x) ? 0 : 1; // ниже/выше диагонали y=x
      std::printf("%.4f %.4f %.6f %.6f\n", x / 100.0, y / 100.0, baryDepth(tin, face, q),
                  cloughTocherAt(tin, vg, face, q));
    }
  }
  return 0;
}
