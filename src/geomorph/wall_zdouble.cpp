#include "geomorph/wall_zdouble.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "predicates.h"

namespace leadline
{

namespace
{

// Датум суши/берега: пустая (сухая) сторона стены садится на 0 (107). Шаг 2 (высота причала)
// заменит это на конфигурируемый параметр со знаком (верх причала над нулём).
constexpr double kCoastlineDatum = 0.0;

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

// Знаковая удвоенная площадь (a,b,c), точно в __int128 — веса P1 (как в sample.cpp).
__int128 det2(const Point &a, const Point &b, const Point &c)
{
  return static_cast<__int128>(b.x - a.x) * (c.y - a.y) - static_cast<__int128>(b.y - a.y) * (c.x - a.x);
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
  if (u >= 0 && (s.pos >= 0 || s.neg >= 0))
  {
    // Пустая сторона = суша без узлов -> датум берега 0 (107). Берег рвётся от глубины до нуля даже
    // когда с тыла нет данных. Обе стороны с данными (пирс-в-воде) — прежняя логика глубже=water.
    const double a = (s.pos >= 0) ? tin.depth[static_cast<std::size_t>(s.pos)] : kCoastlineDatum;
    const double b = (s.neg >= 0) ? tin.depth[static_cast<std::size_t>(s.neg)] : kCoastlineDatum;
    r.water = std::max(a, b);
    r.back = std::min(a, b);
    r.resolved = true;
  }
  else
  {
    r.water = r.back = tin.depth[static_cast<std::size_t>(v)]; // оба бока пусты -> одно-z (= наив)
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

WallField buildWallField(const Dcel &dcel, const TinField &tin)
{
  const std::vector<bool> isWall = markWallNodes(dcel);
  const std::size_t n = dcel.vertices.size();
  WallField wf;
  wf.ref.assign(n, -1);
  wf.posZ.assign(n, 0.0);
  wf.negZ.assign(n, 0.0);
  for (int v = 0; v < static_cast<int>(n); ++v)
  {
    if (!isWall[static_cast<std::size_t>(v)])
    {
      continue;
    }
    const int u = wallRefNeighbor(dcel, v);
    const SidePair s = (u >= 0) ? nearestPerSide(dcel, isWall, v, u) : SidePair{};
    if (u < 0 || (s.pos < 0 && s.neg < 0))
    {
      continue; // нет направления стены или оба бока пусты -> ref=-1 (фолбэк на наив)
    }
    // Пустой бок = суша -> датум берега 0 (107): берег рвётся вода->0 без данных с тыла.
    wf.ref[static_cast<std::size_t>(v)] = u;
    wf.posZ[static_cast<std::size_t>(v)] = (s.pos >= 0) ? tin.depth[static_cast<std::size_t>(s.pos)] : kCoastlineDatum;
    wf.negZ[static_cast<std::size_t>(v)] = (s.neg >= 0) ? tin.depth[static_cast<std::size_t>(s.neg)] : kCoastlineDatum;
  }
  return wf;
}

namespace
{

// z угла corner грани с центроидом cen: у узла-стены подставить posZ/negZ по геом. стороне (узел->ref).
double cornerZ(const TinField &tin, const WallField &wf, int corner, const Point &cen)
{
  if (wf.ref[static_cast<std::size_t>(corner)] < 0)
  {
    return tin.depth[static_cast<std::size_t>(corner)];
  }
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int side = orient2d(v[static_cast<std::size_t>(corner)],
                            v[static_cast<std::size_t>(wf.ref[static_cast<std::size_t>(corner)])], cen);
  if (side == 0)
  {
    return tin.depth[static_cast<std::size_t>(corner)];
  }
  return side > 0 ? wf.posZ[static_cast<std::size_t>(corner)] : wf.negZ[static_cast<std::size_t>(corner)];
}

} // namespace

double wallBaryDepth(const TinField &tin, const WallField &wf, int face, Point q)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = v[static_cast<std::size_t>(t.a)];
  const Point &b = v[static_cast<std::size_t>(t.b)];
  const Point &c = v[static_cast<std::size_t>(t.c)];
  const Point cen{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
  const double za = cornerZ(tin, wf, t.a, cen);
  const double zb = cornerZ(tin, wf, t.b, cen);
  const double zc = cornerZ(tin, wf, t.c, cen);
  return (static_cast<double>(det2(q, b, c)) * za + static_cast<double>(det2(a, q, c)) * zb +
          static_cast<double>(det2(a, b, q)) * zc) /
         static_cast<double>(det2(a, b, c));
}

} // namespace leadline
