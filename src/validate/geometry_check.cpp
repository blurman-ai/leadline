#include "validate/geometry_check.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <utility>

#include "predicates.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

const char *violationKindNames[] = {"NonFiniteDepth", "DegenerateTriangle", "NonManifoldEdge", "MissingVertexRef"};

// Compute midpoint of an edge (half-edge origin and destination).
Point edgeMidpoint(const Dcel &dcel, int he)
{
  const int origin = dcel.halfEdges[static_cast<std::size_t>(he)].origin;
  const int next = dcel.halfEdges[static_cast<std::size_t>(he)].next;
  const int dest = dcel.halfEdges[static_cast<std::size_t>(next)].origin;

  const Point &pOrigin = dcel.vertices[static_cast<std::size_t>(origin)];
  const Point &pDest = dcel.vertices[static_cast<std::size_t>(dest)];

  return Point{(pOrigin.x + pDest.x) / 2, (pOrigin.y + pDest.y) / 2};
}

// Check 1: any non-finite (NaN/Inf) vertex depth.
void checkNonFiniteDepth(const TinField &tin, std::vector<Violation> &out)
{
  const std::size_t numVertices = tin.ct.mesh.vertices.size();
  if (tin.depth.size() != numVertices)
  {
    return;
  }
  for (std::size_t v = 0; v < numVertices; ++v)
  {
    if (!std::isfinite(tin.depth[v]))
    {
      const Point &p = tin.ct.mesh.vertices[v];
      out.push_back(Violation{ViolationKind::NonFiniteDepth, -1, static_cast<double>(p.x), static_cast<double>(p.y),
                              "vertex " + std::to_string(v) + " depth=" + (std::isnan(tin.depth[v]) ? "nan" : "inf")});
    }
  }
}

// Check 2: out-of-range triangle vertex (MissingVertexRef), or collinear triangle via exact orient2d
// (DegenerateTriangle). The exact integer predicate is constraint #3 — no floating-point area, no epsilon.
void checkTriangles(const TinField &tin, std::vector<Violation> &out)
{
  const std::size_t numVertices = tin.ct.mesh.vertices.size();
  const std::vector<Point> &verts = tin.ct.mesh.vertices;
  const std::vector<Triangle> &tris = tin.ct.mesh.triangles;
  for (std::size_t f = 0; f < tris.size(); ++f)
  {
    const Triangle &t = tris[f];
    if (static_cast<std::size_t>(t.a) >= numVertices || static_cast<std::size_t>(t.b) >= numVertices ||
        static_cast<std::size_t>(t.c) >= numVertices)
    {
      out.push_back(Violation{ViolationKind::MissingVertexRef, static_cast<int>(f), 0.0, 0.0,
                              "triangle " + std::to_string(f) + " vertex index out of range"});
      continue;
    }
    if (orient2d(verts[static_cast<std::size_t>(t.a)], verts[static_cast<std::size_t>(t.b)],
                 verts[static_cast<std::size_t>(t.c)]) == 0)
    {
      const Point c = faceCentroid(tin, static_cast<int>(f));
      out.push_back(Violation{ViolationKind::DegenerateTriangle, static_cast<int>(f), static_cast<double>(c.x),
                              static_cast<double>(c.y), "triangle " + std::to_string(f) + " is collinear"});
    }
  }
}

// Check 3: DCEL integrity — out-of-range refs (MissingVertexRef) or asymmetric twins (NonManifoldEdge).
void checkDcel(const TinField &tin, const Dcel &dcel, std::vector<Violation> &out)
{
  const std::size_t nf = tin.ct.mesh.triangles.size();
  const std::size_t nv = tin.ct.mesh.vertices.size();
  const std::size_t nh = dcel.halfEdges.size();
  for (std::size_t i = 0; i < nh; ++i)
  {
    const HalfEdge &he = dcel.halfEdges[i];
    const bool refBad = he.face < 0 || static_cast<std::size_t>(he.face) >= nf || he.origin < 0 ||
                        static_cast<std::size_t>(he.origin) >= nv || he.next < 0 ||
                        static_cast<std::size_t>(he.next) >= nh || he.twin >= static_cast<int>(nh);
    if (refBad)
    {
      out.push_back(Violation{ViolationKind::MissingVertexRef, he.face, 0.0, 0.0,
                              "half-edge " + std::to_string(i) + " has out-of-range reference"});
      continue;
    }
    if (he.twin >= 0 && dcel.halfEdges[static_cast<std::size_t>(he.twin)].twin != static_cast<int>(i))
    {
      const Point m = edgeMidpoint(dcel, static_cast<int>(i));
      out.push_back(
          Violation{ViolationKind::NonManifoldEdge, he.face, static_cast<double>(m.x), static_cast<double>(m.y),
                    "half-edge " + std::to_string(i) + " and " + std::to_string(he.twin) + " twins mismatch"});
    }
  }
}

// Undirected edge of a triangulation and how faces use it (#153 legality audit).
struct EdgeUse
{
  int faces[2] = {-1, -1};
  int count = 0;
  int dirSum = 0; // +1 for each face that walks the edge low->high, -1 for high->low
};

using EdgeKey = std::pair<int, int>;

std::set<EdgeKey> lockedEdges(const ConstrainedTriangulation &ct)
{
  std::set<EdgeKey> out;
  for (const ConstraintSegment &c : ct.constrained)
  {
    out.insert({std::min(c.u, c.v), std::max(c.u, c.v)});
  }
  return out;
}

void useEdges(const Triangle &t, int face, std::map<EdgeKey, EdgeUse> &edges)
{
  const int cyc[3][2] = {{t.a, t.b}, {t.b, t.c}, {t.c, t.a}};
  for (int k = 0; k < 3; ++k)
  {
    EdgeUse &e = edges[{std::min(cyc[k][0], cyc[k][1]), std::max(cyc[k][0], cyc[k][1])}];
    e.faces[e.count < 2 ? e.count : 1] = face;
    ++e.count;
    e.dirSum += cyc[k][0] < cyc[k][1] ? 1 : -1;
  }
}

// Apex of the face across an interior edge (the vertex that is not on the edge), or -1.
int oppositeApex(const ConstrainedTriangulation &ct, const EdgeKey &e, int face)
{
  const Triangle &t = ct.mesh.triangles[static_cast<std::size_t>(face)];
  if (t.a != e.first && t.a != e.second)
  {
    return t.a;
  }
  return (t.b != e.first && t.b != e.second) ? t.b : t.c;
}

void auditEdge(const ConstrainedTriangulation &ct, const EdgeKey &key, const EdgeUse &e,
               const std::set<EdgeKey> &locked, CdtLegality &out)
{
  if (e.count > 2 || (e.count == 2 && e.dirSum != 0))
  {
    ++out.badIncidence;
  }
  if (e.count != 2 || locked.count(key) != 0)
  {
    return;
  }
  const Triangle &t1 = ct.mesh.triangles[static_cast<std::size_t>(e.faces[0])];
  const std::vector<Point> &v = ct.mesh.vertices;
  if (inCircle(v[static_cast<std::size_t>(t1.a)], v[static_cast<std::size_t>(t1.b)], v[static_cast<std::size_t>(t1.c)],
               v[static_cast<std::size_t>(oppositeApex(ct, key, e.faces[1]))]) > 0)
  {
    ++out.nonDelaunay;
  }
}

} // namespace

const char *violationKindName(ViolationKind k)
{
  const int idx = static_cast<int>(k);
  if (idx >= 0 && idx < 4)
  {
    return violationKindNames[idx];
  }
  return "Unknown";
}

std::vector<Violation> geometrySmokeCheck(const TinField &tin, const Dcel &dcel)
{
  std::vector<Violation> violations;
  checkNonFiniteDepth(tin, violations);
  checkTriangles(tin, violations);
  checkDcel(tin, dcel, violations);
  return violations;
}

CdtLegality cdtLegality(const ConstrainedTriangulation &ct)
{
  CdtLegality out;
  const std::vector<Point> &v = ct.mesh.vertices;
  std::map<EdgeKey, EdgeUse> edges;
  for (std::size_t f = 0; f < ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = ct.mesh.triangles[f];
    if (orient2d(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                 v[static_cast<std::size_t>(t.c)]) <= 0)
    {
      ++out.inverted;
    }
    useEdges(t, static_cast<int>(f), edges);
  }
  const std::set<EdgeKey> locked = lockedEdges(ct);
  for (const auto &kv : edges)
  {
    auditEdge(ct, kv.first, kv.second, locked, out);
  }
  for (const EdgeKey &e : locked)
  {
    out.missingConstraints += edges.find(e) == edges.end() ? 1 : 0;
  }
  return out;
}

void writeViolations(std::FILE *out, const std::vector<Violation> &violations)
{
  for (const auto &v : violations)
  {
    std::fprintf(out, "%s face=%d x=%.1f y=%.1f %s\n", violationKindName(v.kind), v.face, v.x, v.y, v.detail.c_str());
  }
}

} // namespace leadline
