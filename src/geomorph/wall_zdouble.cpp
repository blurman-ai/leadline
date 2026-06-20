#include "geomorph/wall_zdouble.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "predicates.h"

namespace leadline
{

namespace
{

// Ближайшие не-стенные соседи узла по разные стороны линии стены (индексы; -1 — нет).
struct SidePair
{
  int pos = -1; // orient2d > 0
  int neg = -1; // orient2d < 0
};

std::int64_t sqDist(const Point &a, const Point &b)
{
  const std::int64_t dx = a.x - b.x;
  const std::int64_t dy = a.y - b.y;
  return dx * dx + dy * dy;
}

// Узлы, инцидентные хотя бы одному wall-полуребру (origin или dest).
std::vector<bool> markWallNodes(const Dcel &dcel)
{
  std::vector<bool> isWall(dcel.vertices.size(), false);
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(h)].wall)
    {
      isWall[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(h)].origin)] = true;
      isWall[static_cast<std::size_t>(halfEdgeDest(dcel, h))] = true;
    }
  }
  return isWall;
}

// Опорный сосед-стена узла v (задаёт линию стены): наименьший dest wall-полуребра из v; -1 — нет.
int wallRefNeighbor(const Dcel &dcel, int v)
{
  int u = -1;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(h)];
    if (e.origin == v && e.wall)
    {
      const int d = halfEdgeDest(dcel, h);
      u = (u < 0) ? d : std::min(u, d);
    }
  }
  return u;
}

// Ближайший не-стенной сосед v с каждой стороны линии (v->u). Сторона = знак точного orient2d;
// wall-сосед/коллинеарный (side==0) пропускается. Ties -> меньший индекс (детерминизм).
SidePair nearestPerSide(const Dcel &dcel, const std::vector<bool> &isWall, int v, int u)
{
  const Point &pv = dcel.vertices[static_cast<std::size_t>(v)];
  const Point &pu = dcel.vertices[static_cast<std::size_t>(u)];
  SidePair best;
  std::int64_t posD2 = 0, negD2 = 0;
  for (int h = 0; h < static_cast<int>(dcel.halfEdges.size()); ++h)
  {
    if (dcel.halfEdges[static_cast<std::size_t>(h)].origin != v)
    {
      continue;
    }
    const int w = halfEdgeDest(dcel, h);
    const Point &pw = dcel.vertices[static_cast<std::size_t>(w)];
    const int side = isWall[static_cast<std::size_t>(w)] ? 0 : orient2d(pv, pu, pw);
    if (side == 0)
    {
      continue;
    }
    int &bw = side > 0 ? best.pos : best.neg;
    std::int64_t &bd = side > 0 ? posD2 : negD2;
    const std::int64_t d2 = sqDist(pv, pw);
    if (bw < 0 || d2 < bd || (d2 == bd && w < bw))
    {
      bw = w;
      bd = d2;
    }
  }
  return best;
}

// Сторона-зависимая глубина одного узла стены: глубже = water; нет пары сторон -> фолбэк на одно-z.
WallSideDepth resolveNode(const Dcel &dcel, const TinField &tin, const std::vector<bool> &isWall, int v)
{
  WallSideDepth r;
  r.node = v;
  const int u = wallRefNeighbor(dcel, v);
  const SidePair s = (u >= 0) ? nearestPerSide(dcel, isWall, v, u) : SidePair{};
  if (s.pos >= 0 && s.neg >= 0)
  {
    const double a = tin.depth[static_cast<std::size_t>(s.pos)];
    const double b = tin.depth[static_cast<std::size_t>(s.neg)];
    r.water = std::max(a, b);
    r.back = std::min(a, b);
    r.resolved = true;
  }
  else
  {
    r.water = r.back = tin.depth[static_cast<std::size_t>(v)]; // фолбэк: одно-z (= наив)
  }
  return r;
}

} // namespace

std::vector<WallSideDepth> wallSideDepths(const Dcel &dcel, const TinField &tin)
{
  const std::vector<bool> isWall = markWallNodes(dcel);
  std::vector<WallSideDepth> out;
  for (int v = 0; v < static_cast<int>(dcel.vertices.size()); ++v)
  {
    if (isWall[static_cast<std::size_t>(v)])
    {
      out.push_back(resolveNode(dcel, tin, isWall, v));
    }
  }
  return out;
}

} // namespace leadline
