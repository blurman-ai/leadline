#include "geomorph/curvature.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include "interpolate/local_quad.h"

namespace leadline
{

namespace
{

double dist(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return std::sqrt(dx * dx + dy * dy);
}

// Изотропные гауссовы веса (для кривизны направление не навязываем).
std::vector<double> isoWeights(const TinField &tin, const std::vector<int> &nodes, Point q, double h)
{
  std::vector<double> w;
  w.reserve(nodes.size());
  for (const int v : nodes)
  {
    const double d = dist(tin.ct.mesh.vertices[static_cast<std::size_t>(v)], q) / h;
    w.push_back(std::exp(-0.5 * d * d));
  }
  return w;
}

// Знаковая plan-кривизна из коэффициентов фита [a,b,c,d,e,f]; масштаб (2/h)/g2^1.5>0 знак не меняет.
double planCurvFromQuad(const std::array<double, 6> &c)
{
  const double b = c[1];
  const double cy = c[2];
  const double g2 = b * b + cy * cy;
  if (g2 <= 0.0) // нет градиента -> склон/плоско, кривизны не заявляем
  {
    return 0.0;
  }
  return (c[3] * cy * cy - c[4] * b * cy + c[5] * b * b) / std::pow(g2, 1.5);
}

// Знаковая plan-кривизна грани на ОДНОМ масштабе: фит по k-ring соседству с гауссовыми весами
// масштаба h. nullopt, когда фит вырожден (мало узлов / коллинеарность) — масштаб не голосует.
// Контекст (tin/dcel/af/face/q) приходит через захват caller'а (один кадр геометрии на точку).
using ScaleCurv = std::function<std::optional<double>(int k, double h)>;

ScaleCurv makeScaleCurv(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> seeds{t.a, t.b, t.c};
  return [&tin, &dcel, &af, seeds, q](int k, double h) -> std::optional<double>
  {
    const std::vector<int> nodes = kRingNodes(af, dcel, seeds, k);
    const std::optional<std::array<double, 6>> c = fitLocalQuad(tin, nodes, isoWeights(tin, nodes, q, h), q, h);
    return c ? std::optional<double>(planCurvFromQuad(*c)) : std::nullopt;
  };
}

} // namespace

double planCurvatureAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  const ScaleCurv curv = makeScaleCurv(tin, dcel, af, face, q);
  return curv(af.params.kRing, faceMeanEdge(tin, face)).value_or(0.0);
}

double bankMembershipAt(const TinField &tin, const Dcel &dcel, const AnisoField &af, int face, Point q)
{
  // Характерный масштаб выпуклости банки: kc безразмерна (фит в координатах s=(p−q)/h), у банки
  // |kc|~1, у плеча канала/склона ~0.1. Голос масштаба — нечёткая принадлежность к выпуклости
  // clamp(kc/kKappa0, 0, 1), а НЕ булев знак: слабая «выпуклость» шума знака не считается банкой
  // (Fisher-Wood-Cheng 2004 — величина признака, не только знак). Калибровано по аналитике (тест).
  constexpr double kKappa0 = 0.7;
  constexpr int kMaxScale = 3; // масштабы k-ring 1..3 (Fisher-Wood-Cheng: устойчивость по диапазону)
  const ScaleCurv curv = makeScaleCurv(tin, dcel, af, face, q);
  const double h0 = faceMeanEdge(tin, face);
  double sum = 0.0; // Σ нечётких голосов выпуклости по масштабам
  int scales = 0;   // масштабы с валидным фитом
  for (int k = 1; k <= kMaxScale; ++k)
  {
    // больший радиус -> большее сглаживание: масштаб весов растёт пропорционально радиусу окна
    const std::optional<double> kc = curv(k, h0 * k);
    if (!kc)
    {
      continue;
    }
    ++scales;
    sum += std::clamp(*kc / kKappa0, 0.0, 1.0);
  }
  return (scales > 0) ? sum / scales : 0.0;
}

} // namespace leadline
