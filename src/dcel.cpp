#include <array>
#include <cstddef>
#include <map>
#include <numeric>
#include <utility>
#include <vector>

#include "dcel_ops.h"

namespace leadline
{

namespace
{

const HalfEdge &heAt(const Dcel &d, int he) { return d.halfEdges[static_cast<std::size_t>(he)]; }
HalfEdge &heAt(Dcel &d, int he) { return d.halfEdges[static_cast<std::size_t>(he)]; }

// The half-edges by their origin, in index order: those of vertex v stand in `list` from first[v] to first[v + 1].
struct OutgoingEdges
{
  std::vector<std::size_t> first;
  std::vector<int> list;
};

// Three half-edges per triangle: origin, face, next (CCW cycle). twin/flags — later.
void buildHalfEdges(const ConstrainedTriangulation &ct, Dcel &d)
{
  for (int ti = 0; ti < static_cast<int>(ct.mesh.triangles.size()); ++ti)
  {
    const Triangle &t = ct.mesh.triangles[static_cast<std::size_t>(ti)];
    const std::array<int, 3> v = {t.a, t.b, t.c};
    const int base = 3 * ti;
    for (int k = 0; k < 3; ++k)
    {
      HalfEdge &he = heAt(d, base + k);
      he.origin = v[static_cast<std::size_t>(k)];
      he.face = ti;
      he.next = base + (k + 1) % 3;
    }
  }
}

OutgoingEdges outgoingEdges(const Dcel &d)
{
  OutgoingEdges out;
  out.first.assign(d.vertices.size() + 1, 0);
  for (const HalfEdge &he : d.halfEdges)
  {
    ++out.first[static_cast<std::size_t>(he.origin) + 1];
  }
  std::partial_sum(out.first.begin(), out.first.end(), out.first.begin());
  std::vector<std::size_t> next(out.first.begin(), out.first.end() - 1);
  out.list.resize(d.halfEdges.size());
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    out.list[next[static_cast<std::size_t>(heAt(d, he).origin)]++] = he;
  }
  return out;
}

// The half-edge from u to v, the last one where there are several, or -1.
int halfEdgeFromTo(const Dcel &d, const OutgoingEdges &out, int u, int v)
{
  const std::size_t begin = out.first[static_cast<std::size_t>(u)];
  for (std::size_t i = out.first[static_cast<std::size_t>(u) + 1]; i > begin; --i)
  {
    if (halfEdgeDest(d, out.list[i - 1]) == v)
    {
      return out.list[i - 1];
    }
  }
  return -1;
}

void pairTwins(Dcel &d, const OutgoingEdges &out)
{
  for (int he = 0; he < static_cast<int>(d.halfEdges.size()); ++he)
  {
    heAt(d, he).twin = halfEdgeFromTo(d, out, halfEdgeDest(d, he), heAt(d, he).origin);
  }
}

void applyFlags(const ConstrainedTriangulation &ct, Dcel &d, const OutgoingEdges &out)
{
  for (const ConstraintSegment &c : ct.constrained)
  {
    for (const int he : {halfEdgeFromTo(d, out, c.u, c.v), halfEdgeFromTo(d, out, c.v, c.u)})
    {
      if (he >= 0)
      {
        heAt(d, he).constrained = true;
        heAt(d, he).wall = c.wall;
      }
    }
  }
}

} // namespace

int halfEdgeDest(const Dcel &dcel, int he) { return heAt(dcel, heAt(dcel, he).next).origin; }

int apexOf(const Dcel &dcel, int he) { return heAt(dcel, heAt(dcel, heAt(dcel, he).next).next).origin; }

int neighborFace(const Dcel &dcel, int he)
{
  const HalfEdge &h = heAt(dcel, he);
  if (h.wall || h.twin < 0)
  {
    return -1;
  }
  return heAt(dcel, h.twin).face;
}

Dcel buildDcel(const ConstrainedTriangulation &ct)
{
  Dcel d;
  d.vertices = ct.mesh.vertices;
  d.halfEdges.resize(3 * ct.mesh.triangles.size());
  buildHalfEdges(ct, d);
  const OutgoingEdges out = outgoingEdges(d);
  pairTwins(d, out);
  applyFlags(ct, d, out);
  return d;
}

std::map<std::pair<std::int64_t, std::int64_t>, int> vertexIndex(const Dcel &dcel)
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> m;
  for (std::size_t i = 0; i < dcel.vertices.size(); ++i)
  {
    m[{dcel.vertices[i].x, dcel.vertices[i].y}] = static_cast<int>(i);
  }
  return m;
}

} // namespace leadline
