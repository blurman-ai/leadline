#include "geomorph/skeleton.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "geomorph/bank_pit.h"
#include "geomorph/flat_correct.h"

namespace leadline
{

namespace
{

// Contour vertices: incident to at least one constrained-NOT-wall half-edge (= isobath segment).
// Soundings belong to no constraint; wall nodes — only to wall edges. Tag BOTH endpoints: a contour
// AT hull boundary has only one half-edge (reverse outside), so origin-only would miss dest-vertex of
// boundary contour.
std::vector<bool> contourVertices(const Dcel &dcel)
{
  std::vector<bool> isC(dcel.vertices.size(), false);
  for (int he = 0; he < static_cast<int>(dcel.halfEdges.size()); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
    if (e.constrained && !e.wall)
    {
      isC[static_cast<std::size_t>(e.origin)] = true;
      isC[static_cast<std::size_t>(halfEdgeDest(dcel, he))] = true;
    }
  }
  return isC;
}

// Midpoint of edge of two integer vertices, snapped to integer grid (integer division — ≤0.5 cell, v2-relax).
Point edgeMidpoint(const Point &p, const Point &q) { return Point{(p.x + q.x) / 2, (p.y + q.y) / 2}; }

// Deduplication of coordinate-matching vertices to compact indices (common to prune/polylines).
struct PointIds
{
  std::map<std::pair<std::int64_t, std::int64_t>, int> id;
  std::vector<Point> pts;
  int of(const Point &p)
  {
    const auto key = std::make_pair(p.x, p.y);
    const auto it = id.find(key);
    if (it != id.end())
    {
      return it->second;
    }
    const int n = static_cast<int>(pts.size());
    id.emplace(key, n);
    pts.push_back(p);
    return n;
  }
};

} // namespace

std::vector<AxisSegment> contourSkeleton(const TinField &tin, const Dcel &dcel)
{
  const std::vector<bool> isC = contourVertices(dcel);
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  std::vector<AxisSegment> axis;
  for (std::size_t f = 0; f < tin.ct.mesh.triangles.size(); ++f)
  {
    std::array<Point, 3> mids{};
    int nChords = 0;
    for (int k = 0; k < 3; ++k)
    {
      const int he = 3 * static_cast<int>(f) + k;
      const HalfEdge &e = dcel.halfEdges[static_cast<std::size_t>(he)];
      const int w = halfEdgeDest(dcel, he);
      if (!e.constrained && e.twin >= 0 && isC[static_cast<std::size_t>(e.origin)] &&
          isC[static_cast<std::size_t>(w)] && nChords < 3)
      {
        mids[static_cast<std::size_t>(nChords)] =
            edgeMidpoint(v[static_cast<std::size_t>(e.origin)], v[static_cast<std::size_t>(w)]);
        ++nChords;
      }
    }
    if (nChords == 2)
    {
      axis.push_back(AxisSegment{mids[0], mids[1], static_cast<int>(f)});
    }
  }
  return axis;
}

namespace
{

// Union-find on segment endpoints (chord midpoints): point index -> component representative.
struct Dsu
{
  std::vector<int> parent;
  int find(int x)
  {
    while (parent[static_cast<std::size_t>(x)] != x)
    {
      parent[static_cast<std::size_t>(x)] = parent[static_cast<std::size_t>(parent[static_cast<std::size_t>(x)])];
      x = parent[static_cast<std::size_t>(x)];
    }
    return x;
  }
  void unite(int a, int b) { parent[static_cast<std::size_t>(find(a))] = find(b); }
};

// DSU over deduplicated vertices: registers endpoints, then unites endpoints of each segment.
Dsu buildSegmentDsu(const std::vector<AxisSegment> &segments, PointIds &ids)
{
  for (const AxisSegment &s : segments)
  {
    ids.of(s.a); // both endpoints registered to know size before DSU construction
    ids.of(s.b);
  }
  Dsu dsu;
  dsu.parent.resize(ids.pts.size());
  for (int i = 0; i < static_cast<int>(ids.pts.size()); ++i)
  {
    dsu.parent[static_cast<std::size_t>(i)] = i;
  }
  for (const AxisSegment &s : segments)
  {
    dsu.unite(ids.of(s.a), ids.of(s.b));
  }
  return dsu;
}

// Total edge length of each connected component (key — DSU representative).
std::map<int, double> componentLengths(const std::vector<AxisSegment> &segments, Dsu &dsu, PointIds &ids)
{
  std::map<int, double> compLen;
  for (const AxisSegment &s : segments)
  {
    compLen[dsu.find(ids.of(s.a))] += dist(s.a, s.b);
  }
  return compLen;
}

} // namespace

std::vector<AxisSegment> pruneSkeletonComponents(const std::vector<AxisSegment> &segments, double minLength)
{
  PointIds ids;
  Dsu dsu = buildSegmentDsu(segments, ids);
  const std::map<int, double> compLen = componentLengths(segments, dsu, ids);
  std::vector<AxisSegment> out;
  for (const AxisSegment &s : segments)
  {
    if (compLen.at(dsu.find(ids.of(s.a))) >= minLength)
    {
      out.push_back(s);
    }
  }
  return out;
}

namespace
{

// Farthest vertex from chord [lo,hi]: its index and perpendicular deviation.
struct FarPoint
{
  std::size_t idx;
  double dist;
};
FarPoint farthestFromChord(const std::vector<Point> &pts, std::size_t lo, std::size_t hi)
{
  const Point &a = pts[lo];
  const Point &b = pts[hi];
  const double dx = static_cast<double>(b.x - a.x);
  const double dy = static_cast<double>(b.y - a.y);
  const double len = std::sqrt(dx * dx + dy * dy);
  FarPoint far{lo, -1.0};
  for (std::size_t i = lo + 1; i < hi; ++i)
  {
    const double px = static_cast<double>(pts[i].x - a.x);
    const double py = static_cast<double>(pts[i].y - a.y);
    const double d = len > 0.0 ? std::fabs(px * dy - py * dx) / len : std::sqrt(px * px + py * py);
    if (d > far.dist)
    {
      far = {i, d};
    }
  }
  return far;
}

// Douglas-Peucker: mark keep[] vertices whose perpendicular deviation from chord [lo,hi] > tol.
void douglasPeucker(const std::vector<Point> &pts, std::size_t lo, std::size_t hi, double tol, std::vector<char> &keep)
{
  if (hi <= lo + 1)
  {
    return;
  }
  const FarPoint far = farthestFromChord(pts, lo, hi);
  if (far.dist > tol)
  {
    keep[far.idx] = 1;
    douglasPeucker(pts, lo, far.idx, tol, keep);
    douglasPeucker(pts, far.idx, hi, tol, keep);
  }
}

std::vector<Point> simplify(const std::vector<Point> &pts, double tol)
{
  if (pts.size() < 3)
  {
    return pts;
  }
  std::vector<char> keep(pts.size(), 0);
  keep.front() = 1;
  keep.back() = 1;
  douglasPeucker(pts, 0, pts.size() - 1, tol, keep);
  std::vector<Point> out;
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    if (keep[i] != 0)
    {
      out.push_back(pts[i]);
    }
  }
  return out;
}

// Skeleton adjacency graph: vertices deduplicated in ids, nbr[v] — list of neighbor vertices.
std::vector<std::vector<int>> buildAdjacency(const std::vector<AxisSegment> &segments, PointIds &ids)
{
  std::vector<std::vector<int>> nbr;
  for (const AxisSegment &s : segments)
  {
    const int a = ids.of(s.a);
    const int b = ids.of(s.b);
    nbr.resize(static_cast<std::size_t>(std::max(a, b)) + 1);
    nbr[static_cast<std::size_t>(a)].push_back(b);
    nbr[static_cast<std::size_t>(b)].push_back(a);
  }
  return nbr;
}

std::pair<int, int> edgeKey(int a, int b) { return std::make_pair(std::min(a, b), std::max(a, b)); }

// Traverse chain from (s -> start) to end/branch; marks traversed edges in usedEdge.
std::vector<Point> traceChain(const std::vector<std::vector<int>> &nbr, const std::vector<Point> &pt,
                              std::set<std::pair<int, int>> &usedEdge, int s, int start)
{
  std::vector<Point> poly{pt[static_cast<std::size_t>(s)]};
  int prev = s;
  int cur = start;
  while (true)
  {
    usedEdge.insert(edgeKey(prev, cur));
    poly.push_back(pt[static_cast<std::size_t>(cur)]);
    const std::vector<int> &nb = nbr[static_cast<std::size_t>(cur)];
    if (nb.size() != 2)
    {
      break;
    }
    const int next = nb[0] == prev ? nb[1] : nb[0];
    if (usedEdge.count(edgeKey(cur, next)) != 0) // edge already used
    {
      break;
    }
    prev = cur;
    cur = next;
  }
  return poly;
}

} // namespace

std::vector<std::vector<Point>> skeletonPolylines(const std::vector<AxisSegment> &segments, double tol)
{
  PointIds ids;
  const std::vector<std::vector<int>> nbr = buildAdjacency(segments, ids);
  std::set<std::pair<int, int>> usedEdge;
  std::vector<std::vector<Point>> out;
  for (int s = 0; s < static_cast<int>(nbr.size()); ++s)
  {
    if (nbr[static_cast<std::size_t>(s)].size() == 2) // start chain only from end/branch
    {
      continue;
    }
    for (const int start : nbr[static_cast<std::size_t>(s)])
    {
      if (usedEdge.count(edgeKey(s, start)) == 0)
      {
        out.push_back(simplify(traceChain(nbr, ids.pts, usedEdge, s, start), tol));
      }
    }
  }
  return out;
}

// Deep(1)/bank(2) class flooded across connected flat regions: detectFlatFeatures classifies only RIM
// faces (interior flats have same-level neighbours, so it skips them); flood the rim verdict inward so
// a whole channel-bottom pocket is marked, not just its edge.
std::vector<int> floodFlatClass(const TinField &tin, const Dcel &dcel)
{
  std::vector<int> cls(tin.ct.mesh.triangles.size(), 0);
  std::vector<int> stack;
  for (const FlatFeature &f : detectFlatFeatures(tin, dcel))
  {
    if (f.face >= 0)
    {
      cls[static_cast<std::size_t>(f.face)] = f.isBank ? 2 : 1;
      stack.push_back(f.face);
    }
  }
  while (!stack.empty())
  {
    const int f = stack.back();
    stack.pop_back();
    for (int k = 0; k < 3; ++k)
    {
      const int g = neighborFace(dcel, 3 * f + k);
      if (g >= 0 && cls[static_cast<std::size_t>(g)] == 0 && isFlatFace(tin, g))
      {
        cls[static_cast<std::size_t>(g)] = cls[static_cast<std::size_t>(f)];
        stack.push_back(g);
      }
    }
  }
  return cls;
}

std::vector<AxisSegment> thalwegOnFlats(const TinField &tin, const Dcel &dcel, const std::vector<AxisSegment> &segments)
{
  const std::vector<int> cls = floodFlatClass(tin, dcel);
  std::vector<AxisSegment> out;
  for (const AxisSegment &s : segments)
  {
    if (s.face >= 0 && cls[static_cast<std::size_t>(s.face)] == 1) // channel-bottom flat only
    {
      out.push_back(s);
    }
  }
  return out;
}

} // namespace leadline
