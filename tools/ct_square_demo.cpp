// Минимальная демонстрация + КРИТЕРИИ гладкости/излома: квадрат 10 м, диагональ A-C=5 м, B-D=7 м,
// вершинные нормали вертикальные (нулевой градиент). Сэмплит P1 (naive) и Clough-Tocher; печатает
// сетку "x y znaive zct bendnaive bendct" в stdout и три скалярных критерия в stderr. Логика — C++.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <utility>
#include <vector>

#include "cdt.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/sample.h"
#include "tin_field.h"

using namespace leadline;

namespace
{
constexpr double kDeg = 57.29577951308232;
constexpr int kN = 80;            // узлов сетки на сторону
constexpr double kGridPerM = 100; // 1000 grid-единиц = 10 м

struct V3
{
  double x, y, z;
};
V3 cross3(const V3 &a, const V3 &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double angBetween(const V3 &a, const V3 &b)
{
  const double na = std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z);
  const double nb = std::sqrt(b.x * b.x + b.y * b.y + b.z * b.z);
  const double c = (a.x * b.x + a.y * b.y + a.z * b.z) / (na * nb);
  return std::acos(std::max(-1.0, std::min(1.0, c))) * kDeg;
}

double at(const std::vector<double> &g, int i, int j) { return g[static_cast<std::size_t>(j * (kN + 1) + i)]; }

// Плотность изгибной энергии (thin-plate) z_xx²+2z_xy²+z_yy² в узле (0 на границе).
double bendDensity(const std::vector<double> &g, int i, int j, double h)
{
  if (i < 1 || j < 1 || i >= kN || j >= kN)
  {
    return 0.0;
  }
  const double zxx = (at(g, i + 1, j) - 2 * at(g, i, j) + at(g, i - 1, j)) / (h * h);
  const double zyy = (at(g, i, j + 1) - 2 * at(g, i, j) + at(g, i, j - 1)) / (h * h);
  const double zxy =
      (at(g, i + 1, j + 1) - at(g, i - 1, j + 1) - at(g, i + 1, j - 1) + at(g, i - 1, j - 1)) / (4 * h * h);
  return zxx * zxx + 2 * zxy * zxy + zyy * zyy;
}

double dirDensity(const std::vector<double> &g, int i, int j, double h)
{
  const double zx = (at(g, i + 1, j) - at(g, i - 1, j)) / (2 * h);
  const double zy = (at(g, i, j + 1) - at(g, i, j - 1)) / (2 * h);
  return zx * zx + zy * zy;
}
} // namespace

int main()
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}}; // ABC (y≤x), ACD (y≥x); общая диагональ A-C
  std::vector<double> depth = {5.0, 7.0, 5.0, 7.0};
  const TinField tin = buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
  const std::vector<std::array<double, 2>> vg(4, {0.0, 0.0}); // вертикальные нормали → нулевой градиент
  const double h = 10.0 / kN;

  std::vector<double> zn(static_cast<std::size_t>((kN + 1) * (kN + 1)));
  std::vector<double> zc(zn.size());
  for (int j = 0; j <= kN; ++j)
  {
    for (int i = 0; i <= kN; ++i)
    {
      const auto x = static_cast<std::int64_t>((1000.0 * i) / kN);
      const auto y = static_cast<std::int64_t>((1000.0 * j) / kN);
      const Point q{x, y};
      const int face = (y <= x) ? 0 : 1;
      zn[static_cast<std::size_t>(j * (kN + 1) + i)] = baryDepth(tin, face, q);
      zc[static_cast<std::size_t>(j * (kN + 1) + i)] = cloughTocherAt(tin, vg, face, q);
    }
  }

  std::printf("# x_m y_m znaive zct bendnaive bendct\n");
  double dirN = 0, dirC = 0, benN = 0, benC = 0;
  for (int j = 0; j <= kN; ++j)
  {
    for (int i = 0; i <= kN; ++i)
    {
      const double bn = bendDensity(zn, i, j, h);
      const double bc = bendDensity(zc, i, j, h);
      std::printf("%.4f %.4f %.6f %.6f %.6e %.6e\n", i * h, j * h, at(zn, i, j), at(zc, i, j), bn, bc);
      if (i >= 1 && j >= 1 && i < kN && j < kN)
      {
        benN += bn * h * h;
        benC += bc * h * h;
        dirN += dirDensity(zn, i, j, h) * h * h;
        dirC += dirDensity(zc, i, j, h) * h * h;
      }
    }
  }

  // --- критерии излома на единственном внутреннем ребре (диагональ A-C) ---
  const V3 a{0, 0, 5};
  const V3 b{10, 0, 7};
  const V3 c{10, 10, 5};
  const V3 d{0, 10, 7};
  const double dihP1 = angBetween(cross3({b.x - a.x, b.y - a.y, b.z - a.z}, {c.x - a.x, c.y - a.y, c.z - a.z}),
                                  cross3({c.x - a.x, c.y - a.y, c.z - a.z}, {d.x - a.x, d.y - a.y, d.z - a.z}));
  const std::array<double, 2> g0 = cloughTocherGradAt(tin, vg, 0, Point{500, 500});
  const std::array<double, 2> g1 = cloughTocherGradAt(tin, vg, 1, Point{500, 500});
  const double dihCT =
      angBetween({-g0[0] * kGridPerM, -g0[1] * kGridPerM, 1.0}, {-g1[0] * kGridPerM, -g1[1] * kGridPerM, 1.0});
  std::fprintf(stderr,
               "КРИТЕРИИ на квадрате (диагональ A-C):\n"
               "  1) Двугранный угол нормалей на ребре (crease):  P1 = %.2f°    CT = %.4f°\n"
               "  2) Изгибная энергия thin-plate ∫(z_xx²+2z_xy²+z_yy²):  P1 = %.3e   CT = %.3e   (P1/CT = %.0f×)\n"
               "  3) Дирихле (membrane) ∫|∇z|²:                  P1 = %.4f    CT = %.4f   (≈ равны → НЕ различает)\n",
               dihP1, dihCT, benN, benC, benN / benC, dirN, dirC);
  return 0;
}
