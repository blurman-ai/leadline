#include "interpolate/sample.h"

#include <cstddef>

#include "predicates.h"

namespace leadline
{

namespace
{

// Точная удвоенная знаковая площадь треугольника (a,b,c) в __int128 (orient2d даёт только знак).
__int128 det2(const Point &a, const Point &b, const Point &c)
{
  const __int128 bax = static_cast<__int128>(b.x - a.x);
  const __int128 bay = static_cast<__int128>(b.y - a.y);
  const __int128 cax = static_cast<__int128>(c.x - a.x);
  const __int128 cay = static_cast<__int128>(c.y - a.y);
  return bax * cay - bay * cax;
}

const Point &faceCorner(const Dcel &dcel, int he)
{
  return dcel.vertices[static_cast<std::size_t>(dcel.halfEdges[static_cast<std::size_t>(he)].origin)];
}

int faceCount(const Dcel &dcel) { return static_cast<int>(dcel.halfEdges.size() / 3); }

// Полуребро грани f, через которое надо шагнуть к q (q справа от CCW-ребра), или -1 если q внутри.
int crossEdge(const Dcel &dcel, int f, Point q)
{
  for (int e = 0; e < 3; ++e)
  {
    const int he = 3 * f + e;
    if (orient2d(faceCorner(dcel, he), dcel.vertices[static_cast<std::size_t>(halfEdgeDest(dcel, he))], q) < 0)
    {
      return he;
    }
  }
  return -1;
}

// Резерв: линейный перебор граней (walk не сошёлся — редкость в CDT). Детерминирован.
int bruteLocate(const Dcel &dcel, Point q)
{
  for (int f = 0; f < faceCount(dcel); ++f)
  {
    if (crossEdge(dcel, f, q) < 0)
    {
      return f;
    }
  }
  return -1;
}

} // namespace

int locateFace(const Dcel &dcel, Point q, int startFace)
{
  const int nf = faceCount(dcel);
  if (nf == 0)
  {
    return -1;
  }
  int f = (startFace >= 0 && startFace < nf) ? startFace : 0;
  const int cap = 2 * nf + 8;
  for (int iter = 0; iter < cap; ++iter)
  {
    const int he = crossEdge(dcel, f, q);
    if (he < 0)
    {
      return f; // q внутри грани
    }
    const int tw = dcel.halfEdges[static_cast<std::size_t>(he)].twin;
    if (tw < 0)
    {
      return -1; // вышли за оболочку
    }
    f = dcel.halfEdges[static_cast<std::size_t>(tw)].face;
  }
  return bruteLocate(dcel, q);
}

double baryDepth(const TinField &tin, int face, Point q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = tin.ct.mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = tin.ct.mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = tin.ct.mesh.vertices[static_cast<std::size_t>(t.c)];
  const double za = tin.depth[static_cast<std::size_t>(t.a)];
  const double zb = tin.depth[static_cast<std::size_t>(t.b)];
  const double zc = tin.depth[static_cast<std::size_t>(t.c)];
  return (static_cast<double>(det2(q, b, c)) * za + static_cast<double>(det2(a, q, c)) * zb +
          static_cast<double>(det2(a, b, q)) * zc) /
         static_cast<double>(det2(a, b, c));
}

std::optional<double> sampleDepth(const TinField &tin, const Dcel &dcel, Point q, int startFace)
{
  const int f = locateFace(dcel, q, startFace);
  if (f < 0)
  {
    return std::nullopt;
  }
  return baryDepth(tin, f, q);
}

} // namespace leadline
