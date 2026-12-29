#include "interpolate/sample.h"

#include <cstddef>

#include "dcel_ops.h"
#include "interpolate/clough_tocher.h"
#include "land_mask.h"
#include "predicates.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

// Exact doubled signed area of triangle (a,b,c) in __int128 (orient2d gives only sign).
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

// Half-edge of face f through which to step toward q (q is right of CCW-edge), or -1 if q is inside.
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

// Fallback: linear traversal of faces (walk did not converge—rare in CDT). Deterministic.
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
      return f; // q inside face
    }
    const int tw = dcel.halfEdges[static_cast<std::size_t>(he)].twin;
    if (tw < 0)
    {
      return dcel.halfEdges[static_cast<std::size_t>(he)].wall ? bruteLocate(dcel, q) : -1;
    }
    f = dcel.halfEdges[static_cast<std::size_t>(tw)].face;
  }
  return bruteLocate(dcel, q);
}

double baryDepth(const P1Triangle &tri, Point q)
{
  return (static_cast<double>(det2(q, tri.b, tri.c)) * tri.za + static_cast<double>(det2(tri.a, q, tri.c)) * tri.zb +
          static_cast<double>(det2(tri.a, tri.b, q)) * tri.zc) /
         static_cast<double>(det2(tri.a, tri.b, tri.c));
}

double baryDepth(const TinField &tin, int face, Point q)
{
  const P1Triangle t = faceTriangle(tin, face);
  const auto isAt = [&q](Point p) { return p.x == q.x && p.y == q.y; };
  return tin.slope.empty() || isAt(t.a) || isAt(t.b) || isAt(t.c) ? baryDepth(t, q)
                                                                  : cloughTocherPatchAt(tin, tin.slope, face, q);
}

double leastDepth(const TinField &tin, int face)
{
  const P1Triangle t = faceTriangle(tin, face);
  const double corner = std::min({t.za, t.zb, t.zc});
  return tin.slope.empty() ? corner : std::min(corner, cloughTocherPatchControlSpan(tin, tin.slope, face)[0]);
}

std::optional<double> sampleDepth(const TinField &tin, const Dcel &dcel, Point q, int startFace)
{
  const int f = locateFace(dcel, q, startFace);
  if (f < 0 || unknownQuayFace(tin, f))
  {
    return std::nullopt;
  }
  return baryDepth(tin, f, q);
}

} // namespace leadline
