#include "cdt.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "cdt_input.h"
#include "log.h"
#include "predicates.h"
#include "profile/profiler.h"
#include "tin_build.h"
#include "tin_face.h"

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
  std::vector<int> stamp_;   // cavity membership stamp (generation, avoids per-insert O(T) init)
  int stampGen_ = 0;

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
  std::vector<int> cavity(int start, int ip);
  std::vector<Bound> boundary(const std::vector<int> &bad) const;
  [[nodiscard]] bool inCavity(int t) const
  {
    return static_cast<std::size_t>(t) < stamp_.size() && stamp_[static_cast<std::size_t>(t)] == stampGen_;
  }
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
// cavity boundary (not over all triangles — this is the O(n²) → local optimization). Membership is
// a generation stamp into a shared int buffer (reallocated as the mesh grows): a fresh vector<bool>
// per insertion was O(triangles) init per point — the hidden quadratic on 50k-vertex ENC cells.
std::vector<int> Builder::cavity(int start, int ip)
{
  ++stampGen_;
  if (stamp_.size() < tris_.size())
  {
    stamp_.resize(tris_.size(), 0);
  }
  std::vector<int> bad = {start};
  stamp_[static_cast<std::size_t>(start)] = stampGen_;
  for (std::size_t qi = 0; qi < bad.size(); ++qi)
  {
    const int t = bad[qi];
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb < 0 || stamp_[static_cast<std::size_t>(nb)] == stampGen_)
      {
        continue;
      }
      if (inCircumcircle(v, tris_[static_cast<std::size_t>(nb)], ip))
      {
        stamp_[static_cast<std::size_t>(nb)] = stampGen_;
        bad.push_back(nb);
      }
    }
  }
  return bad;
}

// Cavity boundary bad = edges whose neighbor is outside cavity; in (u,v) order as in original triangle
// (CCW) so that (u,v,ip) is CCW "outside-in".
std::vector<Bound> Builder::boundary(const std::vector<int> &bad) const
{
  std::vector<Bound> out;
  for (const int t : bad)
  {
    for (int k = 0; k < 3; ++k)
    {
      const int nb = nbr_[static_cast<std::size_t>(t)][static_cast<std::size_t>(k)];
      if (nb >= 0 && inCavity(nb))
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
  for (const int t : bad)
  {
    dead_[static_cast<std::size_t>(t)] = true;
  }
  const std::vector<Bound> bnd = boundary(bad);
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

// Add super-triangle encompassing all points; return base index of its vertices. `scale` is an
// exact integer enlargement used only by the batch fallback path; scale=1 is the historical shape.
int addSuperTriangle(std::vector<Point> &v, std::int64_t scale)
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
  const std::int64_t sm = m * scale;
  const int s0 = static_cast<int>(v.size());
  v.push_back(Point{cx - 3 * sm, cy - 2 * sm});
  v.push_back(Point{cx + 3 * sm, cy - 2 * sm});
  v.push_back(Point{cx, cy + 3 * sm});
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

// Register face ti on its three edges.
void attachTri(EdgeMap &m, int ti, const Triangle &t)
{
  addIncidence(m, t.a, t.b, ti);
  addIncidence(m, t.b, t.c, ti);
  addIncidence(m, t.c, t.a, ti);
}

EdgeMap buildEdgeMap(const std::vector<Triangle> &tris)
{
  EdgeMap m;
  m.reserve(tris.size() * 3);
  for (int ti = 0; ti < static_cast<int>(tris.size()); ++ti)
  {
    attachTri(m, ti, tris[static_cast<std::size_t>(ti)]);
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

// Live mesh for the constraint phase. Removed strips are marked dead and retriangulated triangles
// are APPENDED — triangle indices stay stable, so the edge map is maintained incrementally (the
// old lazy full rebuild after every strip rebuild was O(constraints x triangles): ~26 s of the 69 s
// wall on JP44MONC). vTri keeps one incident triangle per vertex for findEntry's fan walk.
struct LiveMesh
{
  std::vector<Triangle> tris;
  std::vector<char> dead;
  EdgeMap map;
  std::vector<int> vTri;
};

// Remove ti from its three edge keys (a boundary edge keeps its outer neighbor).
void detachTri(EdgeMap &m, int ti, const Triangle &t)
{
  for (const std::array<int, 2> &e :
       {std::array<int, 2>{t.a, t.b}, std::array<int, 2>{t.b, t.c}, std::array<int, 2>{t.c, t.a}})
  {
    const std::int64_t key = packEdge(e[0], e[1]);
    const auto it = m.find(key);
    if (it == m.end())
    {
      continue;
    }
    for (int k = 0; k < 2; ++k)
    {
      if (it->second.t[static_cast<std::size_t>(k)] == ti)
      {
        it->second.t[static_cast<std::size_t>(k)] = -1;
      }
    }
    if (it->second.t[0] < 0 && it->second.t[1] < 0)
    {
      m.erase(it);
    }
  }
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

void pushFanNeighbors(const LiveMesh &mesh, const Triangle &tr, int vi, int t, std::vector<int> &stack)
{
  for (const int w : otherTwo(tr, vi))
  {
    const int nb = neighborAcross(mesh.map, vi, w, t);
    if (nb >= 0 && !mesh.dead[static_cast<std::size_t>(nb)])
    {
      stack.push_back(nb);
    }
  }
}

// Fan walk around vi over the edge map from vTri[vi]; nullopt when the walk finds nothing.
std::optional<Entry> fanFindEntry(const LiveMesh &mesh, const std::vector<Point> &P, int vi, int vj)
{
  std::vector<int> visited;
  std::vector<int> stack;
  const int start = mesh.vTri[static_cast<std::size_t>(vi)];
  if (start >= 0 && !mesh.dead[static_cast<std::size_t>(start)])
  {
    stack.push_back(start);
  }
  while (!stack.empty() && visited.size() < 4096)
  {
    const int t = stack.back();
    stack.pop_back();
    if (std::find(visited.begin(), visited.end(), t) != visited.end())
    {
      continue;
    }
    visited.push_back(t);
    const Triangle &tr = mesh.tris[static_cast<std::size_t>(t)];
    const Entry en = classifyIncident(tr, t, P, vi, vj);
    if (en.tri >= 0 || en.split >= 0)
    {
      return en;
    }
    pushFanNeighbors(mesh, tr, vi, t, stack);
  }
  return std::nullopt;
}

// Full-scan fallback for a stale vTri (rare; keeps the old exact semantics).
std::optional<Entry> scanFindEntry(const LiveMesh &mesh, const std::vector<Point> &P, int vi, int vj)
{
  for (int ti = 0; ti < static_cast<int>(mesh.tris.size()); ++ti)
  {
    if (mesh.dead[static_cast<std::size_t>(ti)])
    {
      continue;
    }
    const Triangle &t = mesh.tris[static_cast<std::size_t>(ti)];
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
  return std::nullopt;
}

// Triangle at vi through whose opposite edge (vi,vj) exits. Walks the 1-fan of vi over the edge map
// starting at vTri[vi] (a full mesh scan per constraint was the second O(constraints x triangles)
// tail on 50k-vertex cells); the full scan stays as the stale-index fallback.
Entry findEntry(const LiveMesh &mesh, const std::vector<Point> &P, int vi, int vj)
{
  const std::optional<Entry> fan = fanFindEntry(mesh, P, vi, vj);
  if (fan.has_value())
  {
    return *fan;
  }
  const std::optional<Entry> scanned = scanFindEntry(mesh, P, vi, vj);
  return scanned.has_value() ? *scanned : Entry{};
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

std::string stripFailure(const std::vector<Point> &P, Seg seg, const std::string &reason)
{
  std::ostringstream os;
  os << "delaunayConstrained: strip walk failed: " << reason << " for constraint v" << seg.u << "("
     << P[static_cast<std::size_t>(seg.u)].x << "," << P[static_cast<std::size_t>(seg.u)].y << ")-v" << seg.v << "("
     << P[static_cast<std::size_t>(seg.v)].x << "," << P[static_cast<std::size_t>(seg.v)].y << ")";
  return os.str();
}

// Internal control-flow exception: a failed strip may be retried on a larger exact super-triangle.
class StripWalkError : public std::runtime_error
{
public:
  using std::runtime_error::runtime_error;
};

// Classify the apex of the next crossed triangle. Returns true when the walk ends at either the
// constraint endpoint or a strictly-interior collinear split vertex.
bool finishStripAtApex(const std::vector<Point> &P, Seg seg, int r, Strip &s)
{
  if (r == seg.v)
  {
    return true;
  }
  const int side = orient2d(P[seg.u], P[seg.v], P[r]);
  if (side != 0)
  {
    (side > 0 ? s.left : s.right).push_back(r);
    return false;
  }
  if (!strictlyBetween(P[seg.u], P[seg.v], P[r]))
  {
    throw StripWalkError(stripFailure(P, seg, "collinear apex outside the constraint span"));
  }
  s.split = r;
  return true;
}

// Continue the strip from the current edge (last left/right) to seg.v. Current pl/pr/cur are
// back() of left/right/crossed chains, so no separate state is needed. A segment in a valid
// triangulation crosses each triangle at most once; the slot-count bound turns any future topology
// corruption into an immediate diagnostic instead of unbounded allocation.
void walkStrip(const std::vector<Triangle> &tris, const std::vector<Point> &P, const EdgeMap &m, Seg seg, Strip &s)
{
  while (true)
  {
    if (s.crossed.size() > tris.size())
    {
      throw StripWalkError(stripFailure(P, seg, "crossed more triangles than the mesh contains"));
    }
    const int pl = s.left.back();
    const int pr = s.right.back();
    const int nti = neighborAcross(m, pl, pr, s.crossed.back());
    if (nti < 0)
    {
      throw StripWalkError(stripFailure(P, seg, "walk reached the mesh boundary before the endpoint"));
    }
    s.crossed.push_back(nti);
    if (finishStripAtApex(P, seg, triApex(tris[static_cast<std::size_t>(nti)], pl, pr), s))
    {
      return;
    }
  }
}

// Strip of triangles crossed by (seg) and two chains of boundary vertices (left/right).
// m is the current edgeMap of the mesh (provides neighborAcross in strip-walk without rebuild per step).
Strip collectStrip(const LiveMesh &mesh, const std::vector<Point> &P, Seg seg)
{
  const std::vector<Triangle> &tris = mesh.tris;
  const EdgeMap &m = mesh.map;
  Strip s;
  const Entry en = findEntry(mesh, P, seg.u, seg.v);
  if (en.tri < 0 && en.split < 0)
  {
    throw StripWalkError(stripFailure(P, seg, "no incident triangle properly crosses the segment"));
  }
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

// Is (u,v) already an edge of the mesh? via edgeMap — O(1). collectStrip cannot be called on existing edge
// (findEntry would return empty → UB), so this check is mandatory before it.
bool isMeshEdge(const EdgeMap &m, int u, int v) { return m.find(packEdge(u, v)) != m.end(); }

// Mark the strip's triangles dead, detach their edges, clear stale vTri entries.
void detachStrip(LiveMesh &mesh, const std::vector<int> &crossed)
{
  for (const int ti : crossed)
  {
    mesh.dead[static_cast<std::size_t>(ti)] = 1;
    detachTri(mesh.map, ti, mesh.tris[static_cast<std::size_t>(ti)]);
    for (const int w : {mesh.tris[static_cast<std::size_t>(ti)].a, mesh.tris[static_cast<std::size_t>(ti)].b,
                        mesh.tris[static_cast<std::size_t>(ti)].c})
    {
      if (mesh.vTri[static_cast<std::size_t>(w)] == ti)
      {
        mesh.vTri[static_cast<std::size_t>(w)] = -1;
      }
    }
  }
}

// Attach the appended triangles [base, tris.size()) to the edge map and refresh vTri.
void attachStrip(LiveMesh &mesh, std::size_t base)
{
  mesh.dead.resize(mesh.tris.size(), 0); // appended triangles are live
  for (std::size_t i = base; i < mesh.tris.size(); ++i)
  {
    const Triangle &t = mesh.tris[i];
    addIncidence(mesh.map, t.a, t.b, static_cast<int>(i));
    addIncidence(mesh.map, t.b, t.c, static_cast<int>(i));
    addIncidence(mesh.map, t.c, t.a, static_cast<int>(i));
    for (const int w : {t.a, t.b, t.c})
    {
      const int cur = mesh.vTri[static_cast<std::size_t>(w)];
      if (cur < 0 || mesh.dead[static_cast<std::size_t>(cur)])
      {
        mesh.vTri[static_cast<std::size_t>(w)] = static_cast<int>(i);
      }
    }
  }
}

// Rebuild the crossed strip: mark dead, detach, retriangulate both sides (appended), attach + vTri.
void rebuildCavity(LiveMesh &mesh, const std::vector<Point> &P, const Strip &s, int u, int v)
{
  const std::size_t base = mesh.tris.size();
  detachStrip(mesh, s.crossed);
  retriangulate(P, chainPoly(u, s.left, v), mesh.tris);
  retriangulate(P, chainPoly(u, s.right, v), mesh.tris);
  attachStrip(mesh, base);
}

struct PendingConstraint
{
  ConstraintSegment c;
  std::size_t depth = 0;
};

// Insert constraint c: splits at collinear vertices; otherwise rebuilds cavities. produced collects
// actual edges in the same order as the old depth-first recursion. The explicit LIFO frontier keeps that
// order (right piece pushed before left) while making the split depth bounded by the vertex count.
void insertConstraintEdge(LiveMesh &mesh, const std::vector<Point> &P, const ConstraintSegment &c,
                          std::vector<ConstraintSegment> &produced)
{
  std::vector<PendingConstraint> pending{PendingConstraint{c, 0}};
  while (!pending.empty())
  {
    const PendingConstraint cur = pending.back();
    pending.pop_back();
    if (cur.depth > P.size())
    {
      throw StripWalkError(stripFailure(P, Seg{cur.c.u, cur.c.v}, "constraint split depth exceeds the vertex count"));
    }
    if (isMeshEdge(mesh.map, cur.c.u, cur.c.v))
    {
      produced.push_back(cur.c);
      continue;
    }
    const Strip s = collectStrip(mesh, P, Seg{cur.c.u, cur.c.v});
    if (s.split >= 0)
    {
      pending.push_back(PendingConstraint{ConstraintSegment{s.split, cur.c.v, cur.c.wall}, cur.depth + 1});
      pending.push_back(PendingConstraint{ConstraintSegment{cur.c.u, s.split, cur.c.wall}, cur.depth + 1});
      continue;
    }
    rebuildCavity(mesh, P, s, cur.c.u, cur.c.v);
    produced.push_back(cur.c);
  }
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

// Morton (Z-order) code of a point, coordinates shifted to non-negative and interleaved bit-wise.
// Inserting points in Morton order keeps Bowyer–Watson cavities local on chart-ordered input (raw
// order walks each coastline in sequence, and near-co-linear contour chains then produce huge
// cavities — the O(n²) tail on 50k-vertex cells). Pure function of the coordinates: determinism is
// unchanged; only the triangle collection order in the output differs. (Morton 1966; the standard
// insertion-order practice of Shewchuk's Triangle; jump-and-walk already cited above.)
std::uint64_t spreadBits32(std::uint32_t x)
{
  x = (x | (x << 16)) & 0x0000ffff0000ffffu;
  x = (x | (x << 8)) & 0x00ff00ff00ff00ffu;
  x = (x | (x << 4)) & 0x0f0f0f0f0f0f0f0fu;
  x = (x | (x << 2)) & 0x3333333333333333u;
  x = (x | (x << 1)) & 0x5555555555555555u;
  return x;
}

std::uint64_t mortonKey(const Point &p, const Point &minP)
{
  const std::uint64_t x = static_cast<std::uint64_t>(p.x - minP.x);
  const std::uint64_t y = static_cast<std::uint64_t>(p.y - minP.y);
  return spreadBits32(static_cast<std::uint32_t>(x)) | (spreadBits32(static_cast<std::uint32_t>(y)) << 1);
}

// Morton insertion order (see mortonKey): stable sort keeps duplicate points in input order.
std::vector<int> mortonOrder(const std::vector<Point> &points)
{
  Point minP{points.front().x, points.front().y};
  for (const Point &p : points)
  {
    minP.x = std::min(minP.x, p.x);
    minP.y = std::min(minP.y, p.y);
  }
  std::vector<int> order(points.size());
  std::iota(order.begin(), order.end(), 0);
  std::stable_sort(order.begin(), order.end(),
                   [&points, &minP](int a, int b)
                   {
                     return mortonKey(points[static_cast<std::size_t>(a)], minP) <
                            mortonKey(points[static_cast<std::size_t>(b)], minP);
                   });
  return order;
}

Triangulation buildDelaunay(const std::vector<Point> &points, std::int64_t scale)
{
  Triangulation tri;
  tri.vertices = points;
  if (points.size() < 3)
  {
    return tri;
  }
  const int s0 = addSuperTriangle(tri.vertices, scale);
  Builder b(tri.vertices);
  b.add(ccwTriangle(tri.vertices, s0, s0 + 1, s0 + 2), {-1, -1, -1});
  for (const int ip : mortonOrder(points))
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

Triangulation delaunay(const std::vector<Point> &points) { return buildDelaunay(points, 1); }

// Live mesh over the fresh Delaunay triangulation: one incident triangle per vertex for fan walks.
LiveMesh initLiveMesh(const std::vector<Point> &vertices, std::vector<Triangle> &&tris)
{
  LiveMesh mesh;
  mesh.tris = std::move(tris);
  mesh.dead.assign(mesh.tris.size(), 0);
  mesh.map = buildEdgeMap(mesh.tris);
  mesh.vTri.assign(vertices.size(), -1);
  for (int ti = 0; ti < static_cast<int>(mesh.tris.size()); ++ti)
  {
    for (const int w : {mesh.tris[static_cast<std::size_t>(ti)].a, mesh.tris[static_cast<std::size_t>(ti)].b,
                        mesh.tris[static_cast<std::size_t>(ti)].c})
    {
      if (mesh.vTri[static_cast<std::size_t>(w)] < 0)
      {
        mesh.vTri[static_cast<std::size_t>(w)] = ti;
      }
    }
  }
  return mesh;
}

// Dead-filtered triangle list (stable order: originals minus removed strips).
std::vector<Triangle> liveTriangles(const LiveMesh &mesh)
{
  std::vector<Triangle> out;
  out.reserve(mesh.tris.size());
  for (std::size_t i = 0; i < mesh.tris.size(); ++i)
  {
    if (!mesh.dead[i])
    {
      out.push_back(mesh.tris[i]);
    }
  }
  return out;
}

ConstrainedTriangulation insertConstraints(Triangulation base, const std::vector<ConstraintSegment> &constraints)
{
  ConstrainedTriangulation out;
  out.mesh = std::move(base);
  if (out.mesh.triangles.empty())
  {
    return out;
  }
  std::map<std::pair<int, int>, bool> locked; // constrained edge -> wall flag (provenance for diagnostics)
  LiveMesh mesh = initLiveMesh(out.mesh.vertices, std::move(out.mesh.triangles));
  for (const ConstraintSegment &c : constraints)
  {
    // Constraint already an edge cannot properly cross another mesh edge → locked scan not needed
    // (it was O(constraints^2)). Check crossing only for actually being inserted.
    if (!isMeshEdge(mesh.map, c.u, c.v))
    {
      rejectIfCrossesLocked(out.mesh.vertices, c, locked);
    }
    std::vector<ConstraintSegment> pieces;
    insertConstraintEdge(mesh, out.mesh.vertices, c, pieces);
    for (const ConstraintSegment &p : pieces)
    {
      locked.emplace(edgeKey(p.u, p.v), p.wall);
      out.constrained.push_back(p);
    }
  }
  out.mesh.triangles = liveTriangles(mesh);
  return out;
}

ConstrainedTriangulation delaunayConstrained(const std::vector<Point> &points,
                                             const std::vector<ConstraintSegment> &constraints)
{
  LL_PROFILE_FUNC();
  // 100 is the smallest decade measured to cover the v2 hull rim; 1024 is deterministic headroom.
  // Both stay inside the exact 256-bit incircle range for the project's integer-grid contract.
  for (const std::int64_t scale : {1, 100, 1024})
  {
    try
    {
      return insertConstraints(buildDelaunay(points, scale), constraints);
    }
    catch (const StripWalkError &e)
    {
      if (scale == 1024)
      {
        throw;
      }
      LL_LOG("CDT", "strip walk failed at super-triangle scale %lld: %s; retrying larger",
             static_cast<long long>(scale), e.what());
    }
  }
  throw std::runtime_error("delaunayConstrained: super-triangle retry ladder exhausted");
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
    addSuperTriangle(verts_, 1);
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

// --- 153: live constrained TIN -----------------------------------------------------------------
// Slot table + edge incidence is the adjacency (as in the constraint phase above); versions make a
// face slot a provable identity. No slot ever dies: a rewrite is a death and a birth in one slot.
struct LiveCdt::Impl
{
  CdtInput src;                               // vertices / depths (wall-resolved) / constraints, append-only
  std::vector<Triangle> tris;                 // face slot -> CCW triangle
  std::vector<std::uint64_t> ver;             // face slot -> version, +1 on every rewrite
  EdgeMap map;                                // undirected edge -> incident face slots
  std::unordered_set<std::int64_t> locked;    // constrained / wall edges (packed): never flipped
  std::unordered_set<std::int64_t> wallEdge;  // of those, the wall break-lines (#130 barrier class)
  std::vector<ConstraintSegment> constrained; // as built: the constraint list of every snapshot
  std::vector<std::vector<int>> vFaces;       // vertex -> incident face slots (1-ring walk for #200)
  int originalNodes = 0;                      // prefix of src.nodes that is the pinned chart
  std::vector<unsigned> stamp;                // changed-slot membership stamp for the ring
  unsigned stampGen = 0;
};

namespace
{

// Vertex incidence: every face slot lives in the ring of its three corners, so a 1-ring can be walked
// without rebuilding the DCEL after each insertion.
void addVertexIncidence(LiveCdt::Impl &m, int slot, const Triangle &t)
{
  m.vFaces[static_cast<std::size_t>(t.a)].push_back(slot);
  m.vFaces[static_cast<std::size_t>(t.b)].push_back(slot);
  m.vFaces[static_cast<std::size_t>(t.c)].push_back(slot);
}

void removeVertexIncidence(LiveCdt::Impl &m, int slot, const Triangle &t)
{
  for (const int v : {t.a, t.b, t.c})
  {
    std::vector<int> &ring = m.vFaces[static_cast<std::size_t>(v)];
    const auto it = std::find(ring.begin(), ring.end(), slot);
    if (it != ring.end())
    {
      ring.erase(it);
    }
  }
}

int triVertex(const Triangle &t, int k) { return k == 0 ? t.a : (k == 1 ? t.b : t.c); }

// Slot of vertex v in triangle t.
int vertexSlot(const Triangle &t, int v) { return t.a == v ? 0 : (t.b == v ? 1 : 2); }

const Point &liveVertex(const LiveCdt::Impl &m, int v) { return m.src.nodes[static_cast<std::size_t>(v)]; }

// The old face in `slot` dies (version + 1) and a new one is born with triangle t. Edge incidence is
// the caller's: detach every old triangle BEFORE any attach, or a shared edge briefly has three faces.
void rebirthFace(LiveCdt::Impl &m, int slot, const Triangle &t, TopologyChange &chg)
{
  removeVertexIncidence(m, slot, m.tris[static_cast<std::size_t>(slot)]);
  m.tris[static_cast<std::size_t>(slot)] = t;
  ++m.ver[static_cast<std::size_t>(slot)];
  addVertexIncidence(m, slot, t);
  chg.vanished.push_back(slot);
  chg.created.push_back(slot);
}

// Newborn face (version 1) appended to the slot table.
int appendFace(LiveCdt::Impl &m, const Triangle &t, TopologyChange &chg)
{
  const int slot = static_cast<int>(m.tris.size());
  m.tris.push_back(t);
  m.ver.push_back(1);
  m.stamp.resize(m.tris.size(), 0);
  attachTri(m.map, slot, t);
  addVertexIncidence(m, slot, t);
  chg.created.push_back(slot);
  return slot;
}

// The edge opposite ip in a face, and what a flip would join it to.
struct FlipTarget
{
  int u = -1;
  int v = -1;
  int g = -1; // face across the edge (u, v)
  int y = -1; // apex of that face
};

// y strictly inside the circumcircle of face t: the edge is not locally Delaunay.
bool strictlyNonDelaunay(const LiveCdt::Impl &m, const Triangle &t, int y)
{
  return inCircle(liveVertex(m, t.a), liveVertex(m, t.b), liveVertex(m, t.c), liveVertex(m, y)) > 0;
}

// Both faces of the flip x–y are strictly CCW: the quad around the edge is convex.
bool convexQuad(const LiveCdt::Impl &m, int x, const FlipTarget &e)
{
  const Point &px = liveVertex(m, x);
  const Point &py = liveVertex(m, e.y);
  return orient2d(px, liveVertex(m, e.u), py) > 0 && orient2d(py, liveVertex(m, e.v), px) > 0;
}

// Whether the edge opposite ip in face f may flip to the diagonal ip–y: free (not constrained),
// interior, strictly non-Delaunay, and both new faces strictly CCW (a non-convex quad cannot flip).
bool mayFlip(const LiveCdt::Impl &m, int f, int ip, FlipTarget &e)
{
  const Triangle t = m.tris[static_cast<std::size_t>(f)];
  const int k = vertexSlot(t, ip);
  e.u = triVertex(t, (k + 1) % 3);
  e.v = triVertex(t, (k + 2) % 3);
  if (m.locked.count(packEdge(e.u, e.v)) != 0)
  {
    return false;
  }
  e.g = neighborAcross(m.map, e.u, e.v, f);
  if (e.g < 0)
  {
    return false;
  }
  e.y = triApex(m.tris[static_cast<std::size_t>(e.g)], e.u, e.v);
  return strictlyNonDelaunay(m, t, e.y) && convexQuad(m, ip, e);
}

// Lawson step for the edge opposite the new vertex ip in face f: (x=ip, u, v) with the neighbour (v,
// u, y). A flip rewrites both slots (versions +1); both new faces re-enter the stack. Detach every
// old triangle BEFORE any attach, or a shared edge briefly has three faces.
void legalizeEdge(LiveCdt::Impl &m, int f, int ip, TopologyChange &chg, std::vector<int> &stack)
{
  FlipTarget e;
  if (!mayFlip(m, f, ip, e))
  {
    return;
  }
  const Triangle t = m.tris[static_cast<std::size_t>(f)];
  const Triangle gf{ip, e.u, e.y};
  const Triangle gg{e.y, e.v, ip};
  detachTri(m.map, e.g, m.tris[static_cast<std::size_t>(e.g)]);
  detachTri(m.map, f, t);
  rebirthFace(m, e.g, gg, chg);
  rebirthFace(m, f, gf, chg);
  attachTri(m.map, e.g, gg);
  attachTri(m.map, f, gf);
  stack.push_back(f);
  stack.push_back(e.g);
}

// Lawson legalization of the star around the new vertex ip: every face on the stack contains ip, the
// edge opposite ip is checked, and both faces of a flip re-enter the stack.
void legalizeStar(LiveCdt::Impl &m, std::vector<int> stack, int ip, TopologyChange &chg)
{
  while (!stack.empty())
  {
    const int f = stack.back();
    stack.pop_back();
    legalizeEdge(m, f, ip, chg, stack);
  }
}

// Surviving faces adjacent to a changed slot: their neighbourhood changed although they did not.
void collectRing(LiveCdt::Impl &m, const TopologyChange &chg, std::vector<int> &ring)
{
  ++m.stampGen;
  for (const int slot : chg.created)
  {
    m.stamp[static_cast<std::size_t>(slot)] = m.stampGen;
  }
  for (const int slot : chg.created)
  {
    const Triangle &t = m.tris[static_cast<std::size_t>(slot)];
    for (const std::array<int, 2> &e :
         {std::array<int, 2>{t.a, t.b}, std::array<int, 2>{t.b, t.c}, std::array<int, 2>{t.c, t.a}})
    {
      const int nb = neighborAcross(m.map, e[0], e[1], slot);
      if (nb >= 0 && m.stamp[static_cast<std::size_t>(nb)] != m.stampGen)
      {
        ring.push_back(nb);
      }
    }
  }
}

void sortUnique(std::vector<int> &v)
{
  std::sort(v.begin(), v.end());
  v.erase(std::unique(v.begin(), v.end()), v.end());
}

// Insert p strictly inside face f: split f into three, legalize, report the exact change.
int insertLive(LiveCdt::Impl &m, const Point &p, double z, int f, TopologyChange &chg)
{
  const Triangle t = m.tris[static_cast<std::size_t>(f)];
  if (!strictlyInsideTriangle(liveVertex(m, t.a), liveVertex(m, t.b), liveVertex(m, t.c), p))
  {
    return -1;
  }
  const int ip = static_cast<int>(m.src.nodes.size());
  m.src.nodes.push_back(p);
  m.src.depth.push_back(z);
  m.src.wallNode.push_back(false);
  m.vFaces.emplace_back();
  const Triangle f0{t.a, t.b, ip};
  const Triangle f1{t.b, t.c, ip};
  const Triangle f2{t.c, t.a, ip};
  detachTri(m.map, f, t);
  rebirthFace(m, f, f0, chg);
  attachTri(m.map, f, f0);
  const int g1 = appendFace(m, f1, chg);
  const int g2 = appendFace(m, f2, chg);
  legalizeStar(m, {f, g1, g2}, ip, chg);
  collectRing(m, chg, chg.ring);
  sortUnique(chg.vanished);
  sortUnique(chg.created);
  sortUnique(chg.ring);
  return ip;
}

void initLiveFromCt(LiveCdt::Impl &m, const CdtInput &in, const ConstrainedTriangulation &ct, int originalNodes)
{
  m.src = in;
  m.tris = ct.mesh.triangles;
  m.ver.assign(m.tris.size(), 0);
  m.stamp.assign(m.tris.size(), 0);
  m.map = buildEdgeMap(m.tris);
  m.vFaces.assign(m.src.nodes.size(), {});
  for (int slot = 0; slot < static_cast<int>(m.tris.size()); ++slot)
  {
    addVertexIncidence(m, slot, m.tris[static_cast<std::size_t>(slot)]);
  }
  m.originalNodes = originalNodes;
  m.constrained = ct.constrained;
  for (const ConstraintSegment &c : m.constrained)
  {
    m.locked.insert(packEdge(c.u, c.v));
    if (c.wall)
    {
      m.wallEdge.insert(packEdge(c.u, c.v));
    }
  }
}

void initLive(LiveCdt::Impl &m, const CdtInput &in)
{
  const ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  initLiveFromCt(m, in, ct, static_cast<int>(in.nodes.size()));
}

} // namespace

LiveCdt::LiveCdt(const CdtInput &in) : impl_(std::make_unique<Impl>()) { initLive(*impl_, in); }
LiveCdt::LiveCdt(const CdtInput &in, const ConstrainedTriangulation &ct, int originalNodeCount)
    : impl_(std::make_unique<Impl>())
{
  initLiveFromCt(*impl_, in, ct, originalNodeCount);
}

LiveCdt::~LiveCdt() = default;
LiveCdt::LiveCdt(LiveCdt &&) noexcept = default;
LiveCdt &LiveCdt::operator=(LiveCdt &&) noexcept = default;

int LiveCdt::faceCount() const { return static_cast<int>(impl_->tris.size()); }

int LiveCdt::vertexCount() const { return static_cast<int>(impl_->src.nodes.size()); }

std::uint64_t LiveCdt::version(int face) const { return impl_->ver[static_cast<std::size_t>(face)]; }

Triangle LiveCdt::face(int face) const { return impl_->tris[static_cast<std::size_t>(face)]; }

P1Triangle LiveCdt::faceP1(int face) const
{
  const Triangle t = impl_->tris[static_cast<std::size_t>(face)];
  return P1Triangle{liveVertex(*impl_, t.a),
                    liveVertex(*impl_, t.b),
                    liveVertex(*impl_, t.c),
                    impl_->src.depth[static_cast<std::size_t>(t.a)],
                    impl_->src.depth[static_cast<std::size_t>(t.b)],
                    impl_->src.depth[static_cast<std::size_t>(t.c)]};
}

const Point &LiveCdt::vertex(int v) const { return liveVertex(*impl_, v); }

double LiveCdt::depth(int v) const { return impl_->src.depth[static_cast<std::size_t>(v)]; }

int LiveCdt::apexAcross(int face, int k) const
{
  const Triangle t = impl_->tris[static_cast<std::size_t>(face)];
  const int u = triVertex(t, (k + 1) % 3);
  const int v = triVertex(t, (k + 2) % 3);
  const int g = neighborAcross(impl_->map, u, v, face);
  return g < 0 ? -1 : triApex(impl_->tris[static_cast<std::size_t>(g)], u, v);
}

bool LiveCdt::edgeFree(int face, int k) const
{
  const Triangle t = impl_->tris[static_cast<std::size_t>(face)];
  return impl_->locked.count(packEdge(triVertex(t, (k + 1) % 3), triVertex(t, (k + 2) % 3))) == 0;
}

bool LiveCdt::edgeWall(int face, int k) const
{
  const Triangle t = impl_->tris[static_cast<std::size_t>(face)];
  return impl_->wallEdge.count(packEdge(triVertex(t, (k + 1) % 3), triVertex(t, (k + 2) % 3))) != 0;
}

int LiveCdt::insert(const Point &p, double z, int face, TopologyChange &change)
{
  return insertLive(*impl_, p, z, face, change);
}

TinField LiveCdt::snapshot() const
{
  return buildTinField(ConstrainedTriangulation{Triangulation{impl_->src.nodes, impl_->tris}, impl_->constrained},
                       impl_->src.depth);
}

const CdtInput &LiveCdt::input() const { return impl_->src; }

namespace
{

// Incident-vertex ids of v, sorted and unique: walking the vertex incidence needs no rebuilt DCEL.
std::vector<int> incidentVertices(const LiveCdt::Impl &m, int v)
{
  std::vector<int> ids;
  for (const int slot : m.vFaces[static_cast<std::size_t>(v)])
  {
    const Triangle &t = m.tris[static_cast<std::size_t>(slot)];
    for (const int w : {t.a, t.b, t.c})
    {
      if (w != v)
      {
        ids.push_back(w);
      }
    }
  }
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  return ids;
}

// Whether a height blend may read across v-w: wall break-lines and water<->land coastlines stay barriers
// (#130 class), every other edge — including a chart contour — is an elastic bar.
bool blendsThrough(const LiveCdt::Impl &m, int v, int w)
{
  if (m.wallEdge.count(packEdge(v, w)) != 0)
  {
    return false;
  }
  const double zv = m.src.depth[static_cast<std::size_t>(v)];
  const double zw = m.src.depth[static_cast<std::size_t>(w)];
  return (zv < 0.0) == (zw < 0.0);
}

double inverseDistanceM(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return 1.0 / std::max(std::sqrt(dx * dx + dy * dy), 1e-6);
}

// Metric length in world metres: the chart's per-axis scales turn grid units into metres (task 133).
double metricLenM(const Point &a, const Point &b, double scaleX, double scaleY)
{
  const double dx = static_cast<double>(a.x - b.x) / scaleX;
  const double dy = static_cast<double>(a.y - b.y) / scaleY;
  return std::max(std::hypot(dx, dy), 1e-6);
}

// One 1-ring member with its angle around the centre vertex, measured in world metric so the fan is the
// real star rather than its grid-space image.
struct RingVertex
{
  int v = -1;
  double angle = 0.0;
};

// The barrier-guarded 1-ring in fan order: incident faces are walked, each contributes the two corners
// blended through from v. A star whose neighbour was dropped (wall break-line / water<->land sign) is
// still a fan order, just with a wide sector where the barrier sits.
void fanOrderedRing(const LiveCdt::Impl &m, int v, double scaleX, double scaleY, std::vector<RingVertex> &out)
{
  const Point c = liveVertex(m, v);
  out.clear();
  for (const int slot : m.vFaces[static_cast<std::size_t>(v)])
  {
    const Triangle &t = m.tris[static_cast<std::size_t>(slot)];
    for (const int w : {t.a, t.b, t.c})
    {
      if (w == v || !blendsThrough(m, v, w))
      {
        continue;
      }
      const Point p = liveVertex(m, w);
      out.push_back(
          RingVertex{w, std::atan2(static_cast<double>(p.y - c.y) / scaleY, static_cast<double>(p.x - c.x) / scaleX)});
    }
  }
  // Angle order is the fan order of a simple star; the id breaks ties between coincident angles.
  std::sort(out.begin(), out.end(), [](const RingVertex &a, const RingVertex &b)
            { return a.angle != b.angle ? a.angle < b.angle : a.v < b.v; });
  out.erase(std::unique(out.begin(), out.end(), [](const RingVertex &a, const RingVertex &b) { return a.v == b.v; }),
            out.end());
}

// Mean-value weights (Floater 2003, *Mean value coordinates*, CAGD 20(1):19-27):
// w_j = (tan(a_{j-1}/2) + tan(a_j/2)) / |v - p_j| with a_j the fan angle between consecutive ring vertices.
// Positive by construction and linear-precise (sum_j w_j (p_j - v) = 0), so the relaxation reproduces an
// affine surface exactly — the property the inverse-distance stencil lacks on an irregular ring (#203).
// False means "not a proper star": a sector reaches pi (a barrier removed a neighbour) or the ring is too
// small, and the caller keeps the inverse-distance stencil, which is what a wall-adjacent vertex had before.
// Sector angles between consecutive ring neighbours, wrapped around the fan. False when a sector reaches pi
// or is empty: the ring is then not a proper star (a barrier removed a neighbour) and has no mean-value form.
bool ringSectors(const std::vector<RingVertex> &ring, std::vector<double> &sector)
{
  constexpr double kPi = 3.14159265358979323846;
  const std::size_t n = ring.size();
  sector.assign(n, 0.0);
  for (std::size_t i = 0; i < n; ++i)
  {
    const double nextAngle = (i + 1 == n) ? ring[0].angle + 2.0 * kPi : ring[i + 1].angle;
    const double gap = nextAngle - ring[i].angle;
    if (gap <= 0.0 || gap >= kPi)
    {
      return false;
    }
    sector[i] = gap;
  }
  return true;
}

bool meanValueWeights(const LiveCdt::Impl &m, int v, double scaleX, double scaleY, std::vector<VertexNeighbour> &out)
{
  std::vector<RingVertex> ring;
  fanOrderedRing(m, v, scaleX, scaleY, ring);
  if (ring.size() < 3)
  {
    return false;
  }
  std::vector<double> sector;
  if (!ringSectors(ring, sector))
  {
    return false;
  }
  const Point c = liveVertex(m, v);
  const std::size_t n = ring.size();
  out.clear();
  out.reserve(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    const double tanPrev = std::tan(sector[(i + n - 1) % n] / 2.0);
    const double tanNext = std::tan(sector[i] / 2.0);
    out.push_back(
        VertexNeighbour{ring[i].v, (tanPrev + tanNext) / metricLenM(c, liveVertex(m, ring[i].v), scaleX, scaleY)});
  }
  return true;
}

} // namespace

int LiveCdt::originalVertexCount() const { return impl_->originalNodes; }

bool LiveCdt::setDepth(int v, double z)
{
  if (v < impl_->originalNodes || v >= static_cast<int>(impl_->src.depth.size()))
  {
    return false;
  }
  impl_->src.depth[static_cast<std::size_t>(v)] = z;
  return true;
}

std::vector<int> LiveCdt::ringVertices(int v) const
{
  LL_PROFILE_SCOPE("live_cdt.ring_vertices");
  std::vector<int> ids = incidentVertices(*impl_, v);
  std::vector<int> out;
  out.reserve(ids.size());
  for (const int w : ids)
  {
    if (blendsThrough(*impl_, v, w))
    {
      out.push_back(w);
    }
  }
  return out;
}

std::vector<int> LiveCdt::incidentFaces(int v) const
{
  if (v < 0 || v >= static_cast<int>(impl_->vFaces.size()))
  {
    return {};
  }
  std::vector<int> out = impl_->vFaces[static_cast<std::size_t>(v)];
  std::sort(out.begin(), out.end());
  return out;
}

bool LiveCdt::edgeBlendsThrough(int u, int v) const { return blendsThrough(*impl_, u, v); }

std::vector<VertexNeighbour> LiveCdt::vertexNeighbours(int v, double scaleX, double scaleY) const
{
  LL_PROFILE_SCOPE("live_cdt.vertex_neighbours");
  std::vector<VertexNeighbour> out;
  if (!meanValueWeights(*impl_, v, scaleX, scaleY, out))
  {
    out.clear();
    for (const int w : ringVertices(v))
    {
      out.push_back(VertexNeighbour{w, inverseDistanceM(liveVertex(*impl_, v), liveVertex(*impl_, w))});
    }
  }
  // Coordinate order, not slot order: a sweep reads its stencil in a relabelling-invariant sequence.
  std::sort(out.begin(), out.end(),
            [this](const VertexNeighbour &a, const VertexNeighbour &b)
            {
              const Point &pa = liveVertex(*impl_, a.v);
              const Point &pb = liveVertex(*impl_, b.v);
              return pa.x != pb.x ? pa.x < pb.x : pa.y < pb.y;
            });
  return out;
}

} // namespace leadline
