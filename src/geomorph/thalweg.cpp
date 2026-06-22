#include "geomorph/thalweg.h"

#include <cstddef>
#include <vector>

namespace leadline
{

namespace
{

// Упорядоченное 1-кольцо вершины v (CCW, обход спиц через next(twin)). Пусто, если v на границе оболочки
// (открытый веер — twin<0) или веер не замкнулся.
std::vector<int> oneRing(const Dcel &d, int startHe)
{
  std::vector<int> ring;
  int h = startHe;
  do
  {
    ring.push_back(halfEdgeDest(d, h));
    const int t = d.halfEdges[static_cast<std::size_t>(h)].twin;
    if (t < 0)
    {
      return {}; // граница
    }
    h = d.halfEdges[static_cast<std::size_t>(t)].next;
  } while (h != startHe);
  return ring;
}

CriticalKind classify(const TinField &tin, int v, const std::vector<int> &ring)
{
  if (ring.size() < 3)
  {
    return CriticalKind::Regular;
  }
  const double zv = -tin.depth[static_cast<std::size_t>(v)];
  const auto higher = [&](int u) // elevation выше; равенство ломаем индексом (simulation of simplicity)
  {
    const double zu = -tin.depth[static_cast<std::size_t>(u)];
    return zu > zv || (zu == zv && u > v);
  };
  int flips = 0;
  const int n = static_cast<int>(ring.size());
  for (int i = 0; i < n; ++i)
  {
    flips += higher(ring[static_cast<std::size_t>(i)]) != higher(ring[static_cast<std::size_t>((i + 1) % n)]) ? 1 : 0;
  }
  if (flips >= 4)
  {
    return CriticalKind::Saddle;
  }
  if (flips == 2)
  {
    return CriticalKind::Regular;
  }
  return higher(ring[0]) ? CriticalKind::Pit : CriticalKind::Peak;
}

} // namespace

std::vector<CriticalPoint> classifyCritical(const TinField &tin, const Dcel &dcel)
{
  const int nv = static_cast<int>(dcel.vertices.size());
  std::vector<int> vertOut(static_cast<std::size_t>(nv), -1);
  for (std::size_t h = 0; h < dcel.halfEdges.size(); ++h)
  {
    const std::size_t o = static_cast<std::size_t>(dcel.halfEdges[h].origin);
    if (vertOut[o] < 0)
    {
      vertOut[o] = static_cast<int>(h);
    }
  }
  std::vector<CriticalPoint> out(static_cast<std::size_t>(nv));
  for (int v = 0; v < nv; ++v)
  {
    const int he = vertOut[static_cast<std::size_t>(v)];
    const CriticalKind k = (he < 0) ? CriticalKind::Regular : classify(tin, v, oneRing(dcel, he));
    out[static_cast<std::size_t>(v)] = CriticalPoint{v, k};
  }
  return out;
}

} // namespace leadline
