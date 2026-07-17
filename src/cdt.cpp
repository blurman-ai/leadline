#include "cdt.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>

#include "predicates.h"
#include "profile/profiler.h"

namespace leadline
{

namespace
{

struct Edge
{
  int u = 0;
  int v = 0;
};

bool sameEdge(const Edge &e, int a, int b) { return (e.u == a && e.v == b) || (e.u == b && e.v == a); }

bool inCircumcircle(const std::vector<Point> &v, const Triangle &t, int p)
{
  return inCircle(v[t.a], v[t.b], v[t.c], v[p]) > 0; // t is already CCW
}

std::array<int, 3> verts(const Triangle &t) { return {t.a, t.b, t.c}; }

// k-th edge of a triangle (CCW): the side opposite vertex k = (verts[(k+1)%3], verts[(k+2)%3]).
Edge triEdge(const Triangle &t, int k)
{
  const std::array<int, 3> idx = verts(t);
  return Edge{idx[static_cast<std::size_t>((k + 1) % 3)], idx[static_cast<std::size_t>((k + 2) % 3)]};
}

// Slot of edge (u,v) in triangle t (as undirected), or -1.
int edgeSlot(const Triangle &t, int u, int v)
{
  for (int k = 0; k < 3; ++k)
  {
    const Edge e = triEdge(t, k);
    if (sameEdge(e, u, v))
    {
      return k;
    }
  }
  return -1;
}

// Boundary edge of a cavity: base (u,v) going into new triangle (u,v,ip), and outer neighbor.
struct Bound
{
  int u = 0;
  int v = 0;
  int nb = -1;
};

// Incremental Bowyer–Watson with triangle adjacency support: this is the data structure
// missing for walk-based point location (Shewchuk, Triangle). nbr_[t][k] is the neighbor
// across the k-th edge (opposite vertex k) or -1 on boundary. Point location is jump-and-walk
// (Mücke–Saias–Zhu 1997); cavity grows via BFS on neighbors (inCircle only at cavity boundary).
struct Builder
{
  const std::vector<Point> &v;
  std::vector<Triangle> tris_;
  std::vector<std::array<int, 3>> nbr_;
  std::vector<bool> dead_;
  std::vector<int> vertTri_; // vertex -> any incident live triangle (walk start)
  int lastLive_ = 0;         // backup walk start if vertex sample is empty

  explicit Builder(const std::vector<Point> &points) : v(points), vertTri_(points.size(), -1) {}

  int add(const Triangle &t, const std::array<int, 3> &nb)
  {
    const int id = static_cast<int>(tris_.size());
    tris_.push_back(t);
    nbr_.push_back(nb);
    dead_.push_back(false);
    setVertTri(t, id);
    lastLive_ = id;
    return id;
  }

  void setVertTri(const Triangle &t, int id)
  {
    for (const int w : verts(t))
    {
      vertTri_[static_cast<std::size_t>(w)] = id;
    }
  }

  // Rewrite neighbor nb's reference across edge (u,v) to newT (fixup adjacency after retriangulation).
  void relink(int nb, int u, int v, int newT)
  {
    if (nb < 0)
    {
      return;
    }
    nbr_[static_cast<std::size_t>(nb)][static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nb)], u, v))] =
        newT;
  }

  int sampleStart(int ip) const;
  int walkTo(int start, const Point &p) const;
  int locate(int ip) const;
  std::vector<int> cavity(int start, int ip) const;
  std::vector<Bound> boundary(const std::vector<int> &bad, const std::vector<bool> &inBad) const;
  void linkSpoke(int nt, int w, int ip, std::map<int, int> &seen);
  void insert(int ip);
};

// Jump-and-walk start (Mücke–Saias–Zhu 1997): deterministically (no RNG) sample
// ~n^(1/3) already-inserted vertices at fixed step and take the triangle of the closest to p.
int Builder::sampleStart(int ip) const
{
  const Point p = v[static_cast<std::size_t>(ip)];
  int step = 1;
  while (step * step * step < (ip > 0 ? ip : 1))
  {
    ++step;
  }
  int t = -1;
  std::int64_t best = -1;
  for (int s = 0; s < ip; s += step)
  {
    const int cand = vertTri_[static_cast<std::size_t>(s)];
    if (cand < 0)
    {
      continue;
    }
    const std::int64_t dx = v[static_cast<std::size_t>(s)].x - p.x;
    const std::int64_t dy = v[static_cast<std::size_t>(s)].y - p.y;
    const std::int64_t d = dx * dx + dy * dy;
    if (best < 0 || d < best)
    {
      best = d;
      t = cand;
    }
  }
  return t < 0 ? lastLive_ : t;
}

// Lawson-walk: while point p is "behind" some edge (orient2d < 0), step to the neighbor across it;
// stop when behind no edge → p is inside (or on edge/boundary). Predicate is exact.
int Builder::walkTo(int start, const Point &p) const
{
  int t = start;
  for (;;)
  {
    int next = -1;
    for (int k = 0; k < 3; ++k)
    {
      const Edge e = triEdge(tris_[static_cast<std::size_t>(t)], k);
      if (orient2d(v[static_cast<std::size_t>(e.u)], v[static_cast<std::size_t>(e.v)], p) < 0)
      {
        next = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
        break;
      }
    }
    if (next < 0)
    {
      return t;
    }
    t = next;
  }
}

int Builder::locate(int ip) const { return walkTo(sampleStart(ip), v[static_cast<std::size_t>(ip)]); }

// Bowyer–Watson cavity around ip: BFS from start through neighbors; inCircle tested only at
// cavity boundary (not over all triangles — this is the O(n²) → local optimization).
std::vector<int> Builder::cavity(int start, int ip) const
{
  std::vector<int> bad = {start};
  std::vector<bool> inBad(tris_.size(), false);
  inBad[static_cast<std::size_t>(start)] = true;
  for (std::size_t qi = 0; qi < bad.size(); ++qi)
  {
    const int t = bad[qi];
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb < 0 || inBad[static_cast<std::size_t>(nb)])
      {
        continue;
      }
      if (inCircumcircle(v, tris_[static_cast<std::size_t>(nb)], ip))
      {
        inBad[static_cast<std::size_t>(nb)] = true;
        bad.push_back(nb);
      }
    }
  }
  return bad;
}

// Cavity boundary bad = edges whose neighbor is outside cavity; in (u,v) order as in original triangle
// (CCW) so that (u,v,ip) is CCW "outside-in".
std::vector<Bound> Builder::boundary(const std::vector<int> &bad, const std::vector<bool> &inBad) const
{
  std::vector<Bound> out;
  for (const int t : bad)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb >= 0 && inBad[static_cast<std::size_t>(nb)])
      {
        continue;
      }
      const Edge e = triEdge(tris_[static_cast<std::size_t>(t)], k);
      out.push_back(Bound{e.u, e.v, nb});
    }
  }
  return out;
}

// Link spokes (ip,w): each base vertex w is split by exactly two new triangles.
// seen[w] remembers the first — link it with current nt through shared edge (ip,w).
void Builder::linkSpoke(int nt, int w, int ip, std::map<int, int> &seen)
{
  const auto it = seen.find(w);
  if (it == seen.end())
  {
    seen.emplace(w, nt);
    return;
  }
  const int other = it->second;
  nbr_[static_cast<std::size_t>(nt)][static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nt)], ip, w))] =
      other;
  nbr_[static_cast<std::size_t>(other)]
      [static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(other)], ip, w))] = nt;
}

// Insert vertex ip: localize, excise cavity, fill with fan (u,v,ip) around its boundary,
// restore adjacency (outer neighbor across base + spokes (ip,w) between adjacent fan triangles).
void Builder::insert(int ip)
{
  const std::vector<int> bad = cavity(locate(ip), ip);
  std::vector<bool> inBad(tris_.size(), false);
  for (const int t : bad)
  {
    inBad[static_cast<std::size_t>(t)] = true;
    dead_[static_cast<std::size_t>(t)] = true;
  }
  const std::vector<Bound> bnd = boundary(bad, inBad);
  std::map<int, int> seen;
  for (const Bound &b : bnd)
  {
    const int nt = add(ccwTriangle(v, b.u, b.v, ip), {-1, -1, -1});
    relink(b.nb, b.u, b.v, nt);
    nbr_[static_cast<std::size_t>(nt)]
        [static_cast<std::size_t>(edgeSlot(tris_[static_cast<std::size_t>(nt)], b.u, b.v))] = b.nb;
    linkSpoke(nt, b.u, ip, seen);
    linkSpoke(nt, b.v, ip, seen);
  }
}

// Add super-triangle encompassing all points; return base index of its vertices.
int addSuperTriangle(std::vector<Point> &v)
{
  std::int64_t minx = v[0].x;
  std::int64_t maxx = v[0].x;
  std::int64_t miny = v[0].y;
  std::int64_t maxy = v[0].y;
  for (const Point &p : v)
  {
    minx = std::min(minx, p.x);
    maxx = std::max(maxx, p.x);
    miny = std::min(miny, p.y);
    maxy = std::max(maxy, p.y);
  }
  const std::int64_t m = std::max(maxx - minx, maxy - miny) + 10;
  const std::int64_t cx = (minx + maxx) / 2;
  const std::int64_t cy = (miny + maxy) / 2;
  const int s0 = static_cast<int>(v.size());
  v.push_back(Point{cx - 3 * m, cy - 2 * m});
  v.push_back(Point{cx + 3 * m, cy - 2 * m});
  v.push_back(Point{cx, cy + 3 * m});
  return s0;
}

// Pack undirected edge into int64 (min<<32|max) — key for edgeMap O(1)-adjacency.
std::int64_t packEdge(int u, int v)
{
  const std::int64_t lo = std::min(u, v);
  const std::int64_t hi = std::max(u, v);
  return (lo << 32) | hi;
}

// --- Insertion of constrained edges (Anglada; see DECISIONS 2026-06-20). Endpoints are existing
// vertices; we introduce no new points. Crossing constraints are detected beforehand (crossesLocked).

std::pair<int, int> edgeKey(int u, int v) { return {std::min(u, v), std::max(u, v)}; }

// Undirected edge → indices of incident triangles (internal edge has exactly 2).
// unordered_map (not std::map): on real chart, strip-walk builds this map over the entire mesh
// hundreds of times, and red-black-tree added seconds of overhead on insertions/rebalancing.
struct EdgeTris
{
  std::array<int, 2> t = {-1, -1};
};
using EdgeMap = std::unordered_map<std::int64_t, EdgeTris>;

void addIncidence(EdgeMap &m, int u, int v, int ti)
{
  EdgeTris &et = m[packEdge(u, v)];
  (et.t[0] < 0 ? et.t[0] : et.t[1]) = ti;
}

EdgeMap buildEdgeMap(const std::vector<Triangle> &tris)
{
  EdgeMap m;
  m.reserve(tris.size() * 3);
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    const Triangle &t = tris[static_cast<std::size_t>(ti)];
    addIncidence(m, t.a, t.b, ti);
    addIncidence(m, t.b, t.c, ti);
    addIncidence(m, t.c, t.a, ti);
  }
  return m;
}

int neighborAcross(const EdgeMap &m, int u, int v, int cur)
{
  const auto it = m.find(packEdge(u, v));
  if (it == m.end())
  {
    return -1;
  }
  for (const int ti : it->second.t)
  {
    if (ti >= 0 && ti != cur)
    {
      return ti;
    }
  }
  return -1;
}

int triApex(const Triangle &t, int u, int v)
{
  if (t.a != u && t.a != v)
  {
    return t.a;
  }
  return (t.b != u && t.b != v) ? t.b : t.c;
}

std::array<int, 2> otherTwo(const Triangle &t, int u)
{
  if (t.a == u)
  {
    return {t.b, t.c};
  }
  return (t.b == u) ? std::array<int, 2>{t.a, t.c} : std::array<int, 2>{t.a, t.b};
}

// d strictly inside circle through (a,b,c), normalized by orientation of the triple.
bool strictlyInCircle(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const int o = orient2d(a, b, c);
  if (o == 0)
  {
    return false;
  }
  const int ic = inCircle(a, b, c, d);
  return (o > 0) ? (ic > 0) : (ic < 0);
}

// p strictly between collinear a and b (vertex lies on constraint segment → splitting).
bool strictlyBetween(const Point &a, const Point &b, const Point &p)
{
  if (orient2d(a, b, p) != 0)
  {
    return false;
  }
  if (a.x != b.x)
  {
    return std::min(a.x, b.x) < p.x && p.x < std::max(a.x, b.x);
  }
  return std::min(a.y, b.y) < p.y && p.y < std::max(a.y, b.y);
}

// First already-locked (constrained) edge that segment (vi,vj) properly crosses; {-1,-1} if none.
// Returns WHICH edge (not just whether) so the rejection can name it — a crossing here always means
// some upstream stage fed us geometry the chart does not contain (task 129), and the caller cannot
// diagnose that from a bare bool.
std::pair<int, int> firstLockedCrossing(const std::vector<Point> &P, int vi, int vj,
                                        const std::map<std::pair<int, int>, bool> &locked)
{
  for (const auto &e : locked)
  {
    if (segProperlyCross(P[vi], P[vj], P[e.first.first], P[e.first.second]))
    {
      return e.first;
    }
  }
  return {-1, -1};
}

std::string describeSeg(const std::vector<Point> &P, int u, int v, bool wall)
{
  std::ostringstream os;
  os << (wall ? "wall" : "contour") << " v" << u << "(" << P[static_cast<std::size_t>(u)].x << ","
     << P[static_cast<std::size_t>(u)].y << ")-v" << v << "(" << P[static_cast<std::size_t>(v)].x << ","
     << P[static_cast<std::size_t>(v)].y << ")";
  return os.str();
}

// Chart features do not cross on a published chart, so this is a bug report about our own input, not a
// property of the data: say exactly what crossed (grid coords; world coords via tools/crossing_audit).
std::string crossingMessage(const std::vector<Point> &P, const ConstraintSegment &c, std::pair<int, int> e, bool eWall)
{
  std::ostringstream os;
  os << "delaunayConstrained: crossing constraints unsupported (v1, single chart)\n"
     << "  inserting: " << describeSeg(P, c.u, c.v, c.wall) << "\n"
     << "  crosses:   " << describeSeg(P, e.first, e.second, eWall) << "\n"
     << "  chart features do not cross on a published chart -- this geometry was manufactured upstream\n"
     << "  (quantization / generalize / stitching). Diagnose with: tools/crossing_audit <chart>  [task 129]";
  return os.str();
}

// Reject a constraint that properly crosses one already locked in. v1 constructs no intersection
// points, so this cannot be honoured -- and on chart data it never legitimately arises (task 129).
void rejectIfCrossesLocked(const std::vector<Point> &P, const ConstraintSegment &c,
                           const std::map<std::pair<int, int>, bool> &locked)
{
  const std::pair<int, int> hit = firstLockedCrossing(P, c.u, c.v, locked);
  if (hit.first >= 0)
  {
    throw std::runtime_error(crossingMessage(P, c, hit, locked.at(hit)));
  }
}

struct Entry
{
  int tri = -1;
  int left = -1;
  int right = -1;
  int split = -1;
};

// Classify triangle t incident to vi: split-vertex on segment, or entry
// (tri/left/right). tri < 0 && split < 0 → wrong triangle.
Entry classifyIncident(const Triangle &t, int triIndex, const std::vector<Point> &P, int vi, int vj)
{
  Entry en;
  const std::array<int, 2> o = otherTwo(t, vi);
  if (strictlyBetween(P[vi], P[vj], P[o[0]]))
  {
    en.split = o[0];
    return en;
  }
  if (strictlyBetween(P[vi], P[vj], P[o[1]]))
  {
    en.split = o[1];
    return en;
  }
  if (segProperlyCross(P[vi], P[vj], P[o[0]], P[o[1]]))
  {
    en.tri = triIndex;
    const bool leftFirst = orient2d(P[vi], P[vj], P[o[0]]) > 0;
    en.left = leftFirst ? o[0] : o[1];
    en.right = leftFirst ? o[1] : o[0];
  }
  return en;
}

// Triangle at vi through whose opposite edge (vi,vj) exits.
Entry findEntry(const std::vector<Triangle> &tris, const std::vector<Point> &P, int vi, int vj)
{
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    const Triangle &t = tris[static_cast<std::size_t>(ti)];
    if (t.a != vi && t.b != vi && t.c != vi)
    {
      continue;
    }
    const Entry en = classifyIncident(t, ti, P, vi, vj);
    if (en.tri >= 0 || en.split >= 0)
    {
      return en;
    }
  }
  return Entry{};
}

struct Strip
{
  std::vector<int> crossed;
  std::vector<int> left;
  std::vector<int> right;
  int split = -1;
};

// Endpoints of the constraint being inserted (packing to keep strip-function arg count ≤ 5).
struct Seg
{
  int u = 0;
  int v = 0;
};

// Continue the strip from the current edge (last left/right) to seg.v. Current pl/pr/cur are
// back() of left/right/crossed chains, so no separate state is needed.
void walkStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, const EdgeMap &m, Seg seg, Strip &s)
{
  while (true)
  {
    const int pl = s.left.back();
    const int pr = s.right.back();
    const int nti = neighborAcross(m, pl, pr, s.crossed.back());
    s.crossed.push_back(nti);
    const int r = triApex(tris[static_cast<std::size_t>(nti)], pl, pr);
    if (r == seg.v)
    {
      return;
    }
    const int side = orient2d(P[seg.u], P[seg.v], P[r]);
    if (side == 0)
    {
      s.split = r;
      return;
    }
    (side > 0 ? s.left : s.right).push_back(r);
  }
}

// Strip of triangles crossed by (seg) and two chains of boundary vertices (left/right).
// m is the current edgeMap of the mesh (provides neighborAcross in strip-walk without rebuild per step).
Strip collectStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, const EdgeMap &m, Seg seg)
{
  Strip s;
  const Entry en = findEntry(tris, P, seg.u, seg.v);
  if (en.split >= 0)
  {
    s.split = en.split;
    return s;
  }
  s.crossed.push_back(en.tri);
  s.left.push_back(en.left);
  s.right.push_back(en.right);
  walkStrip(tris, P, m, seg, s);
  return s;
}

// Triangulate pseudopolygon poly=[a, ..., b] by Delaunay criterion (Anglada): choose vertex
// with empty circumcircle, emit triangle, recurse on two sub-chains.
void retriangulate(const std::vector<Point> &P, const std::vector<int> &poly, std::vector<Triangle> &out)
{
  if (poly.size() < 3)
  {
    return;
  }
  const int a = poly.front();
  const int b = poly.back();
  std::size_t best = 1;
  for (std::size_t k = 2; k + 1 < poly.size(); ++k)
  {
    if (strictlyInCircle(P[a], P[b], P[poly[best]], P[poly[k]]))
    {
      best = k;
    }
  }
  out.push_back(ccwTriangle(P, a, poly[best], b));
  retriangulate(P, std::vector<int>(poly.begin(), poly.begin() + static_cast<std::ptrdiff_t>(best) + 1), out);
  retriangulate(P, std::vector<int>(poly.begin() + static_cast<std::ptrdiff_t>(best), poly.end()), out);
}

std::vector<int> chainPoly(int vi, const std::vector<int> &mid, int vj)
{
  std::vector<int> poly;
  poly.push_back(vi);
  poly.insert(poly.end(), mid.begin(), mid.end());
  poly.push_back(vj);
  return poly;
}

// Remove the crossed strip and re-triangulate both pseudopolygonal sides.
void rebuildCavity(std::vector<Triangle> &tris, const std::vector<Point> &P, const Strip &s, int u, int v)
{
  std::vector<bool> removed(tris.size(), false);
  for (const int ti : s.crossed)
  {
    removed[static_cast<std::size_t>(ti)] = true;
  }
  std::vector<Triangle> kept;
  for (std::size_t i = 0; i < tris.size(); ++i)
  {
    if (!removed[i])
    {
      kept.push_back(tris[i]);
    }
  }
  retriangulate(P, chainPoly(u, s.left, v), kept);
  retriangulate(P, chainPoly(u, s.right, v), kept);
  tris = kept;
}

// Is (u,v) already an edge of the mesh? via edgeMap — O(1). collectStrip cannot be called on existing edge
// (findEntry would return empty → UB), so this check is mandatory before it.
bool isMeshEdge(const EdgeMap &m, int u, int v) { return m.find(packEdge(u, v)) != m.end(); }

// Current mesh edgeMap + staleness flag: after actual rebuild (dirty), map is
// re-built from tris LAZILY — between rebuilds, thousands of existing edges use O(1)-map.
struct LiveEdges
{
  EdgeMap map;
  bool dirty = false;
};

void freshen(LiveEdges &le, const std::vector<Triangle> &tris)
{
  if (le.dirty)
  {
    le.map = buildEdgeMap(tris);
    le.dirty = false;
  }
}

// Insert constraint c: splits at collinear vertex; otherwise rebuilds cavity. produced
// collects actual edges (after splitting). le is lazy edgeMap of mesh (see LiveEdges).
void insertConstraintEdge(std::vector<Triangle> &tris, const std::vector<Point> &P, const ConstraintSegment &c,
                          LiveEdges &le, std::vector<ConstraintSegment> &produced)
{
  freshen(le, tris); // strip-walk and "is-edge?" check require fresh map after rebuild
  if (isMeshEdge(le.map, c.u, c.v))
  {
    produced.push_back(c);
    return;
  }
  const Strip s = collectStrip(tris, P, le.map, Seg{c.u, c.v});
  if (s.split >= 0)
  {
    insertConstraintEdge(tris, P, ConstraintSegment{c.u, s.split, c.wall}, le, produced);
    insertConstraintEdge(tris, P, ConstraintSegment{s.split, c.v, c.wall}, le, produced);
    return;
  }
  rebuildCavity(tris, P, s, c.u, c.v);
  le.dirty = true;
  produced.push_back(c);
}

} // namespace

Triangle ccwTriangle(const std::vector<Point> &v, int a, int b, int c)
{
  if (orient2d(v[a], v[b], v[c]) < 0)
  {
    std::swap(b, c);
  }
  return Triangle{a, b, c};
}

Triangulation delaunay(const std::vector<Point> &points)
{
  Triangulation tri;
  tri.vertices = points;
  if (points.size() < 3)
  {
    return tri;
  }
  const int s0 = addSuperTriangle(tri.vertices);
  Builder b(tri.vertices);
  b.add(ccwTriangle(tri.vertices, s0, s0 + 1, s0 + 2), {-1, -1, -1});
  for (int ip = 0; ip < static_cast<int>(points.size()); ++ip)
  {
    b.insert(ip);
  }
  for (std::size_t i = 0; i < b.tris_.size(); ++i)
  {
    const Triangle &t = b.tris_[i];
    if (!b.dead_[i] && t.a < s0 && t.b < s0 && t.c < s0)
    {
      tri.triangles.push_back(t);
    }
  }
  tri.vertices.resize(static_cast<std::size_t>(s0));
  return tri;
}

ConstrainedTriangulation delaunayConstrained(const std::vector<Point> &points,
                                             const std::vector<ConstraintSegment> &constraints)
{
  LL_PROFILE_FUNC();
  ConstrainedTriangulation out;
  out.mesh = delaunay(points);
  if (out.mesh.triangles.empty())
  {
    return out;
  }
  std::map<std::pair<int, int>, bool> locked; // constrained edge -> wall flag (provenance for diagnostics)
  LiveEdges le{buildEdgeMap(out.mesh.triangles), false};
  for (const ConstraintSegment &c : constraints)
  {
    freshen(le, out.mesh.triangles);
    // Constraint already an edge cannot properly cross another mesh edge → locked scan not needed
    // (it was O(constraints^2)). Check crossing only for actually being inserted.
    if (!isMeshEdge(le.map, c.u, c.v))
    {
      rejectIfCrossesLocked(out.mesh.vertices, c, locked);
    }
    std::vector<ConstraintSegment> pieces;
    insertConstraintEdge(out.mesh.triangles, out.mesh.vertices, c, le, pieces);
    for (const ConstraintSegment &p : pieces)
    {
      locked.emplace(edgeKey(p.u, p.v), p.wall);
      out.constrained.push_back(p);
    }
  }
  return out;
}

// --- 078: incremental local insertion ---------------------------------------------------------
// Long-lived mesh = same Builder from 076 (adjacency + walk + BFS-cavity), but super-triangle and
// vertTri_ persist across insertions. New point is appended to shared vertex buffer (Builder.v references
// it; vector identity is stable across push_back), then locally inserted via b.insert(ip).
struct IncrementalDelaunay::Impl
{
  std::vector<Point> verts_; // seed + super-vertices (Builder.v references this)
  int superBase_ = 0;        // index of first super-vertex (== number of seed points)
  Builder b_;

  explicit Impl(const std::vector<Point> &seed) : verts_(seed), b_(verts_)
  {
    superBase_ = static_cast<int>(verts_.size());
    addSuperTriangle(verts_);
    b_.vertTri_.assign(verts_.size(), -1);
    b_.add(ccwTriangle(verts_, superBase_, superBase_ + 1, superBase_ + 2), {-1, -1, -1});
    for (int ip = 0; ip < superBase_; ++ip)
    {
      b_.insert(ip);
    }
  }

  int insertVertex(const Point &p)
  {
    const int ip = static_cast<int>(verts_.size());
    verts_.push_back(p);
    b_.vertTri_.push_back(-1);
    b_.insert(ip);
    return ip;
  }

  // Snapshot like delaunay(): live triangles without super-vertices, original vertices (including
  // incrementally added, but WITHOUT the super-triple).
  Triangulation snapshot() const
  {
    Triangulation tri;
    tri.vertices.assign(verts_.begin(), verts_.begin() + superBase_);
    tri.vertices.insert(tri.vertices.end(), verts_.begin() + superBase_ + 3, verts_.end());
    for (std::size_t i = 0; i < b_.tris_.size(); ++i)
    {
      const Triangle &t = b_.tris_[i];
      if (b_.dead_[i] || t.a == superBase_ || t.a == superBase_ + 1 || t.a == superBase_ + 2 || t.b == superBase_ ||
          t.b == superBase_ + 1 || t.b == superBase_ + 2 || t.c == superBase_ || t.c == superBase_ + 1 ||
          t.c == superBase_ + 2)
      {
        continue;
      }
      tri.triangles.push_back(remapTri(t));
    }
    return tri;
  }

  // super-vertices occupy [superBase_, superBase_+3); real vertices after them are shifted by -3.
  Triangle remapTri(const Triangle &t) const { return Triangle{remap(t.a), remap(t.b), remap(t.c)}; }

  int remap(int idx) const { return idx < superBase_ ? idx : idx - 3; }
};

IncrementalDelaunay::IncrementalDelaunay(const std::vector<Point> &seed) : impl_(std::make_unique<Impl>(seed)) {}

IncrementalDelaunay::~IncrementalDelaunay() = default;

int IncrementalDelaunay::insertVertex(const Point &p)
{
  const int ip = impl_->insertVertex(p);
  return impl_->remap(ip);
}

Triangulation IncrementalDelaunay::snapshot() const { return impl_->snapshot(); }

} // namespace leadline
