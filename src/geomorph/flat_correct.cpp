#include "geomorph/flat_correct.h"

#include <cstddef>

#include "predicates.h"

namespace leadline
{

namespace
{

// Depth of vertex v in TIN (by index, aligned with vertices).
double depthOf(const TinField &tin, int v) { return tin.depth[static_cast<std::size_t>(v)]; }

// Third (opposite edge he) vertex of the half-edge he's face: face is a triangle, its three half-edges
// are linked by next in a circle; vertex opposite he is the origin of next(next(he)).
int apexOf(const Dcel &dcel, int he)
{
  const int n1 = dcel.halfEdges[static_cast<std::size_t>(he)].next;
  const int n2 = dcel.halfEdges[static_cast<std::size_t>(n1)].next;
  return dcel.halfEdges[static_cast<std::size_t>(n2)].origin;
}

// Flatness of face f by its triangle (vertex indices) and depth.
bool flatTri(const Triangle &t, const std::vector<double> &depth)
{
  const double a = depth[static_cast<std::size_t>(t.a)];
  return a == depth[static_cast<std::size_t>(t.b)] && a == depth[static_cast<std::size_t>(t.c)];
}

// Face with CCW orientation from three vertices (orient2d > 0 => already CCW, else swap b,c).
Triangle ccwTriangle(const std::vector<Point> &v, int a, int b, int c)
{
  if (orient2d(v[static_cast<std::size_t>(a)], v[static_cast<std::size_t>(b)], v[static_cast<std::size_t>(c)]) > 0)
  {
    return Triangle{a, b, c};
  }
  return Triangle{a, c, b};
}

// Flip candidate for flat face f via half-edge he: p,q — edge, r — apex of f, s — apex of neighbor.
struct FlipCand
{
  int g = -1; // neighbor face
  int p = -1, q = -1, r = -1, s = -1;
};

// Is flip of quadrilateral valid (diagonal (p,q) → (r,s))? (1) strictly convex — p and q on opposite
// sides of new diagonal (r,s), exact orient2d; (2) both new faces (r,s,q),(s,r,p) are NOT flat by depth
// (flip actually removes flat face). Swap criterion is NOT Delaunay (inCircle): CDT is already Delaunay-valid,
// Delaunay-flip would never fire (incircle<=0 on every edge → 0 corrections). Ware 1998 flips a flat diagonal
// to non-flat by data-dependent criterion (convexity + level change), intentionally deviating from Delaunay
// to eliminate false terraces.
bool flipValid(const TinField &tin, int p, int q, int r, int s)
{
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const int o1 =
      orient2d(v[static_cast<std::size_t>(r)], v[static_cast<std::size_t>(s)], v[static_cast<std::size_t>(p)]);
  const int o2 =
      orient2d(v[static_cast<std::size_t>(r)], v[static_cast<std::size_t>(s)], v[static_cast<std::size_t>(q)]);
  if (o1 == 0 || o2 == 0 || (o1 > 0) == (o2 > 0))
  {
    return false; // non-convex (or collinear) — flip would create degenerate/overlapping face
  }
  const double dr = depthOf(tin, r), ds = depthOf(tin, s);
  const bool newFlat1 = (dr == ds && ds == depthOf(tin, q));
  const bool newFlat2 = (ds == dr && dr == depthOf(tin, p));
  return !newFlat1 && !newFlat2;
}

// Find first legal flip for flat face f. Traverse 3 half-edges by index (determinism, tie-break = smaller
// local edge index): free edge + non-flat neighbor + flipValid.
FlipCand findFlip(const TinField &tin, const Dcel &dcel, int f)
{
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (int k = 0; k < 3; ++k)
  {
    const int he = 3 * f + k;
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.constrained || e.wall)
    {
      continue;
    }
    const int g = neighborFace(dcel, he);
    if (g < 0 || flatTri(tris[static_cast<std::size_t>(g)], tin.depth))
    {
      continue;
    }
    const FlipCand c{g, e.origin, halfEdgeDest(dcel, he), apexOf(dcel, he), apexOf(dcel, e.twin)};
    if (flipValid(tin, c.p, c.q, c.r, c.s))
    {
      return c;
    }
  }
  return FlipCand{};
}

} // namespace

bool isFlatFace(const TinField &tin, int face)
{
  return flatTri(tin.ct.mesh.triangles[static_cast<std::size_t>(face)], tin.depth);
}

int flatFaceCount(const TinField &tin)
{
  int n = 0;
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    if (flatTri(t, tin.depth))
    {
      ++n;
    }
  }
  return n;
}

FlatCorrectResult correctFlatFaces(const TinField &tin)
{
  FlatCorrectResult res;
  res.tin = tin;
  res.flatBefore = flatFaceCount(tin);

  const Dcel dcel = buildDcel(tin.ct);
  std::vector<Triangle> &tris = res.tin.ct.mesh.triangles;
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<bool> touched(tris.size(), false); // face already involved in flip in this pass

  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    if (touched[f] || !flatTri(tris[f], tin.depth))
    {
      continue;
    }
    const FlipCand c = findFlip(tin, dcel, static_cast<int>(f));
    if (c.g < 0 || touched[static_cast<std::size_t>(c.g)])
    {
      continue;
    }
    tris[f] = ccwTriangle(v, c.r, c.s, c.q);
    tris[static_cast<std::size_t>(c.g)] = ccwTriangle(v, c.s, c.r, c.p);
    touched[f] = true;
    touched[static_cast<std::size_t>(c.g)] = true;
    ++res.flips;
  }

  res.flatAfter = flatFaceCount(res.tin);
  return res;
}

} // namespace leadline
