#include "interpolate/refine.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <set>
#include <utility>

#include "geomorph/flat_correct.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "predicates.h"
#include "tin_build.h"
#include "tin_face.h"

namespace leadline
{

namespace
{

using Key = std::pair<std::int64_t, std::int64_t>;

// Integer centroid of face (snap of division — ≤1 cell, v2-relax DECISIONS). Exact predicates
// below operate on this integer point, robustness is integral.
Point centroid(const Triangulation &mesh, int face)
{
  const Triangle &t = mesh.triangles[static_cast<std::size_t>(face)];
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  return Point{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
}

// Face is refinement candidate. Main criterion: LARGE AND NOT FLAT (mean-edge > threshold,
// different levels → centroid gives intermediate depth, effectively subdivides). Flat face excluded:
// subdividing it multiplies flat faces and creates phantom bracket "escape" (barycentric of equal depths
// = same level with double precision rounding error) — finding 040. refineFlat — separate
// diagnostic mode (includes ONLY flat faces to SHOW that geometry doesn't take them).
bool isCandidate(const TinField &tin, int face, const RefineParams &p)
{
  const bool flat = isFlatFace(tin, face);
  if (p.refineFlat)
  {
    return flat;
  }
  return !flat && p.maxMeanEdge > 0.0 && faceMeanEdge(tin, face) > p.maxMeanEdge;
}

// z of Steiner vertex in bracket of face: min ≤ z ≤ max of corner depths (consequence of convex barycentric;
// check explicitly for invariant).
bool inBracket(const TinField &tin, int face, double z)
{
  const std::array<double, 3> d = faceDepths(tin, face);
  return z >= std::min({d[0], d[1], d[2]}) && z <= std::max({d[0], d[1], d[2]});
}

// One pass: for each candidate face COMPUTE centroid and barycentric depth, check
// "strictly inside and not duplicate", and INSERT via sink (hook decides: to set / also to probe).
// Computation and insertion separated: operator unaware of sink's actions. Return: added in pass.
// Accept face f's centroid as insertion via sink (if strictly inside and not duplicate). Return: accepted.
bool acceptCentroid(const TinField &cur, int f, std::set<Key> &taken, InsertSink &sink, RefineStats &stats)
{
  const Point c = centroid(cur.ct.mesh, f);
  if (!strictlyInsideFace(cur, f, c) || taken.count({c.x, c.y}) != 0)
  {
    ++stats.rejected;
    return false;
  }
  taken.insert({c.x, c.y});
  const double z = baryDepth(cur, f, c);
  stats.bracketViolations += inBracket(cur, f, z) ? 0 : 1;
  sink.insert(c, z); // insertion via hook
  ++stats.inserted;
  return true;
}

// Greedily: insert centroid of SINGLE largest candidate face (one point per pass).
int collectWorst(const TinField &cur, const RefineParams &params, std::set<Key> &taken, InsertSink &sink,
                 RefineStats &stats)
{
  int best = -1;
  double bestEdge = 0.0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    if (!isCandidate(cur, f, params))
    {
      continue;
    }
    const double e = faceMeanEdge(cur, f);
    if (e > bestEdge)
    {
      bestEdge = e;
      best = f;
    }
  }
  return (best >= 0 && acceptCentroid(cur, best, taken, sink, stats)) ? 1 : 0;
}

int collectPass(const TinField &cur, const RefineParams &params, std::set<Key> &taken, InsertSink &sink,
                RefineStats &stats)
{
  if (params.greedyWorstFirst)
  {
    return collectWorst(cur, params, taken, sink, stats);
  }
  int added = 0;
  const int nf = static_cast<int>(cur.ct.mesh.triangles.size());
  for (int f = 0; f < nf; ++f)
  {
    if (isCandidate(cur, f, params) && acceptCentroid(cur, f, taken, sink, stats))
    {
      ++added;
    }
  }
  return added;
}

// Refinement core: passes of centroid insertion via sink, TIN rebuild between passes.
// Returns refined TIN. sink.io() progressively filled with Steiner nodes.
TinField refineCore(const TinField &tin, const RefineParams &params, InsertSink &sink, RefineStats &stats)
{
  stats.flatBefore = flatFaceCount(tin);
  std::set<Key> taken = strip_detail::nodeKeySet(sink.io().nodes);
  TinField cur = tin;
  const int iters = std::max(1, params.maxIterations);
  for (int it = 0; it < iters; ++it)
  {
    if (collectPass(cur, params, taken, sink, stats) == 0)
    {
      break;
    }
    const ConstrainedTriangulation ct = delaunayConstrained(sink.io().nodes, sink.io().constraints);
    cur = buildTinField(ct, sink.io().depth);
    ++stats.iterations;
  }
  stats.flatAfter = flatFaceCount(cur);
  return cur;
}

} // namespace

bool strictlyInsideFace(const TinField &tin, int face, const Point &q)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return strictlyInsideTriangle(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)],
                                v[static_cast<std::size_t>(t.c)], q);
}

RefineResult refine(const TinField &tin, const CdtInput &in, const RefineParams &params)
{
  RefineResult res;
  res.input = in;
  InputSink sink(res.input); // default hook: to node set only (no probe)
  res.tin = refineCore(tin, params, sink, res.stats);
  return res;
}

RefineStats refine(const TinField &tin, const RefineParams &params, InsertSink &sink)
{
  RefineStats stats;
  refineCore(tin, params, sink, stats);
  return stats;
}

RefineParams upscaleRefineParams()
{
  RefineParams rp;
  rp.greedyWorstFirst = true; // one insert -> rebuild -> next on new surface (no clustering)
  rp.maxMeanEdge = 9000.0;    // stop threshold = effective min-distance between inserts
  rp.maxIterations = 600;     // upper limit on number of inserted points
  return rp;
}

} // namespace leadline
