#include "geomorph/bank_pit.h"

#include <cstddef>

namespace leadline
{

namespace
{

// Третья вершина грани, не равная o и d.
int thirdVertex(const Triangle &t, int o, int d)
{
  return (t.a != o && t.a != d) ? t.a : ((t.b != o && t.b != d) ? t.b : t.c);
}

// Средняя глубина апексов соседних граней (через НЕ-стенные/НЕ-constrained рёбра), отличных от level.
// Возвращает {сумма, число}.
std::pair<double, int> neighborApexDepth(const TinField &tin, const Dcel &dcel, int face, double level)
{
  const std::vector<HalfEdge> &he = dcel.halfEdges;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  double sum = 0.0;
  int n = 0;
  for (int e = 0; e < 3; ++e)
  {
    const int h = 3 * face + e;
    const HalfEdge &edge = he[static_cast<std::size_t>(h)];
    if (edge.twin < 0 || edge.constrained || edge.wall)
    {
      continue; // через стену/контур окружение не считаем
    }
    const int nf = he[static_cast<std::size_t>(edge.twin)].face;
    const int o = edge.origin;
    const int d = halfEdgeDest(dcel, h);
    const int apex = thirdVertex(tris[static_cast<std::size_t>(nf)], o, d);
    const double z = tin.depth[static_cast<std::size_t>(apex)];
    if (z != level)
    {
      sum += z;
      ++n;
    }
  }
  return {sum, n};
}

bool isFlat(const TinField &tin, const Triangle &t)
{
  const double za = tin.depth[static_cast<std::size_t>(t.a)];
  return za == tin.depth[static_cast<std::size_t>(t.b)] && za == tin.depth[static_cast<std::size_t>(t.c)];
}

} // namespace

std::vector<FlatFeature> detectFlatFeatures(const TinField &tin, const Dcel &dcel)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  std::vector<FlatFeature> out;
  for (int f = 0; f < static_cast<int>(tris.size()); ++f)
  {
    const Triangle &t = tris[static_cast<std::size_t>(f)];
    if (!isFlat(tin, t))
    {
      continue;
    }
    const double level = tin.depth[static_cast<std::size_t>(t.a)];
    const std::pair<double, int> nbr = neighborApexDepth(tin, dcel, f, level);
    if (nbr.second == 0)
    {
      continue; // окружение всё того же уровня — не классифицируем
    }
    const double mean = nbr.first / nbr.second;
    out.push_back(FlatFeature{f, level, mean > level, mean - level > 0 ? mean - level : level - mean});
  }
  return out;
}

} // namespace leadline
