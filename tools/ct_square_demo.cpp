// Сравнение методов СГЛАЖИВАНИЯ на минимальном примере: квадрат 10 м, диагональ A-C=5 м, B-D=7 м,
// вершинные нормали вертикальные. Сэмплит 4 поверхности и печатает излом (двугранный угол нормалей на
// диагонали-креше) у каждой: P1 (наив), Phong-tessellation (нормаль-бленд), Coons (билинейный лоскут на
// кваде), Clough-Tocher (C1). Логика — C++; рисует plot_ct_demo.py. Вывод stdout: "x y zP1 zPhong zCoons zCT".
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
constexpr int kN = 80;
constexpr double kGridPerM = 100;

struct V3
{
  double x, y, z;
};
V3 operator-(const V3 &a, const V3 &b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
double dot(const V3 &a, const V3 &b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
V3 cross3(const V3 &a, const V3 &b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
double angBetween(const V3 &a, const V3 &b)
{
  return std::acos(std::max(-1.0, std::min(1.0, dot(a, b) / (std::sqrt(dot(a, a)) * std::sqrt(dot(b, b)))))) * kDeg;
}

// 2D барицентрика q в треугольнике (a,b,c).
std::array<double, 3> bary2(const V3 &a, const V3 &b, const V3 &c, double x, double y)
{
  const double d = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
  const double u = ((b.x - x) * (c.y - y) - (b.y - y) * (c.x - x)) / d;
  const double v = ((x - a.x) * (c.y - a.y) - (y - a.y) * (c.x - a.x)) / d;
  return {u, v, 1.0 - u - v};
}

// Phong tessellation (Boubekeur-Alexa 2008): проекция плоской точки на касательные плоскости вершин +
// барицентрический бленд. При ВЕРТИКАЛЬНЫХ нормалях касательные плоскости горизонтальны → возвращает P1.
double phongZ(const std::array<V3, 3> &p, const std::array<V3, 3> &nrm, double x, double y)
{
  const std::array<double, 3> w = bary2(p[0], p[1], p[2], x, y);
  const V3 flat{x, y, w[0] * p[0].z + w[1] * p[1].z + w[2] * p[2].z};
  double z = 0.0;
  for (std::size_t i = 0; i < 3; ++i) // z проекции flat на касательную плоскость вершины p[i]
  {
    const double t = dot(flat - p[i], nrm[i]);
    z += w[i] * (flat.z - t * nrm[i].z);
  }
  return z;
}

// Билинейный лоскут Кунса на кваде ABCD (линейные граничные кривые) = bilinear-интерполяция углов.
double coonsZ(double x, double y)
{
  const double u = x / 10.0;
  const double v = y / 10.0;
  return (1 - u) * (1 - v) * 5.0 + u * (1 - v) * 7.0 + u * v * 5.0 + (1 - u) * v * 7.0;
}
} // namespace

int main()
{
  Triangulation t;
  t.vertices = {{0, 0}, {1000, 0}, {1000, 1000}, {0, 1000}};
  t.triangles = {{0, 1, 2}, {0, 2, 3}}; // ABC (y≤x), ACD (y≥x); диагональ A-C
  std::vector<double> depth = {5.0, 7.0, 5.0, 7.0};
  const TinField tin = buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
  const std::vector<std::array<double, 2>> vg(4, {0.0, 0.0}); // вертикальные нормали

  // 3D-вершины и вертикальные нормали для Phong.
  const std::array<V3, 4> P = {V3{0, 0, 5}, V3{10, 0, 7}, V3{10, 10, 5}, V3{0, 10, 7}};
  const V3 up{0, 0, 1};
  const std::array<std::array<V3, 3>, 2> ph = {{{P[0], P[1], P[2]}, {P[0], P[2], P[3]}}};
  const std::array<std::array<V3, 3>, 2> phn = {{{up, up, up}, {up, up, up}}};

  std::printf("# x_m y_m zP1 zPhong zCoons zCT\n");
  double phongDiff = 0.0;
  for (int j = 0; j <= kN; ++j)
  {
    for (int i = 0; i <= kN; ++i)
    {
      const double xm = (10.0 * i) / kN;
      const double ym = (10.0 * j) / kN;
      const auto gx = static_cast<std::int64_t>(xm * kGridPerM);
      const auto gy = static_cast<std::int64_t>(ym * kGridPerM);
      const Point q{gx, gy};
      const int f = (gy <= gx) ? 0 : 1;
      const double zp1 = baryDepth(tin, f, q);
      const double zph = phongZ(ph[static_cast<std::size_t>(f)], phn[static_cast<std::size_t>(f)], xm, ym);
      phongDiff = std::max(phongDiff, std::fabs(zph - zp1));
      std::printf("%.4f %.4f %.6f %.6f %.6f %.6f\n", xm, ym, zp1, zph, coonsZ(xm, ym), cloughTocherAt(tin, vg, f, q));
    }
  }

  // --- излом (двугранный угол нормалей) на диагонали A-C у каждого метода ---
  const V3 nABC = cross3(P[1] - P[0], P[2] - P[0]);
  const V3 nACD = cross3(P[2] - P[0], P[3] - P[0]);
  const double dihP1 = angBetween(nABC, nACD);
  const std::array<double, 2> g0 = cloughTocherGradAt(tin, vg, 0, Point{500, 500});
  const std::array<double, 2> g1 = cloughTocherGradAt(tin, vg, 1, Point{500, 500});
  const double dihCT =
      angBetween({-g0[0] * kGridPerM, -g0[1] * kGridPerM, 1.0}, {-g1[0] * kGridPerM, -g1[1] * kGridPerM, 1.0});
  std::fprintf(stderr,
               "ИЗЛОМ на диагонали-креше A-C (двугранный угол нормалей; меньше = глаже):\n"
               "  P1 (наив):                 %.2f°   ← фасетный излом\n"
               "  Phong (нормаль-бленд):     %.2f°   (= P1: при вертикальных нормалях не сглаживает; max|Δ|=%.1e)\n"
               "  Coons (билинейный квад):   %.2f°   ← один лоскут, диагонали нет → гладко\n"
               "  Clough-Tocher (C1):        %.4f°  ← C1, излом убран\n",
               dihP1, dihP1, phongDiff, 0.0, dihCT);
  return 0;
}
