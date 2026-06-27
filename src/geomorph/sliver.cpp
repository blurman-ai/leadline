#include "geomorph/sliver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <utility>

#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;

// Angle at vertex a between edges a→b and a→c (degrees), via atan2(|cross|, dot) — robust to obtuse angles.
double angleAt(const Point &a, const Point &b, const Point &c)
{
  const double ux = static_cast<double>(b.x - a.x);
  const double uy = static_cast<double>(b.y - a.y);
  const double vx = static_cast<double>(c.x - a.x);
  const double vy = static_cast<double>(c.y - a.y);
  return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / kPi;
}

double minAngle(const Point &a, const Point &b, const Point &c)
{
  return std::min({angleAt(a, b, c), angleAt(b, c, a), angleAt(c, a, b)});
}

double len2(const Point &a, const Point &b)
{
  const double dx = static_cast<double>(a.x - b.x);
  const double dy = static_cast<double>(a.y - b.y);
  return dx * dx + dy * dy;
}

// Midpoint of longest edge of face (integer).
Point longestEdgeMid(const Point &a, const Point &b, const Point &c)
{
  const double ab = len2(a, b);
  const double bc = len2(b, c);
  const double ca = len2(c, a);
  const Point &p = (ab >= bc && ab >= ca) ? a : (bc >= ca ? b : c);
  const Point &q = (ab >= bc && ab >= ca) ? b : (bc >= ca ? c : a);
  return Point{(p.x + q.x) / 2, (p.y + q.y) / 2};
}

// Vertex indices of longest edge of face.
std::pair<int, int> longestEdgeIdx(const Triangle &t, const std::vector<Point> &v)
{
  const double ab = len2(v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)]);
  const double bc = len2(v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]);
  const double ca = len2(v[static_cast<std::size_t>(t.c)], v[static_cast<std::size_t>(t.a)]);
  if (ab >= bc && ab >= ca)
  {
    return {t.a, t.b};
  }
  return (bc >= ca) ? std::pair<int, int>{t.b, t.c} : std::pair<int, int>{t.c, t.a};
}

// Split constraint ci in half: new midpoint node (Z = average depth of ends), (p,q) → (p,m),(m,q).
void splitConstraint(CdtInput &out, int ci, int p, int q)
{
  const std::size_t pu = static_cast<std::size_t>(p);
  const std::size_t qu = static_cast<std::size_t>(q);
  const Point m{(out.nodes[pu].x + out.nodes[qu].x) / 2, (out.nodes[pu].y + out.nodes[qu].y) / 2};
  const int mi = static_cast<int>(out.nodes.size());
  out.nodes.push_back(m);
  out.depth.push_back((out.depth[pu] + out.depth[qu]) / 2.0);
  out.wallNode.push_back(false);
  const bool w = out.constraints[static_cast<std::size_t>(ci)].wall;
  out.constraints[static_cast<std::size_t>(ci)] = ConstraintSegment{p, mi, w};
  out.constraints.push_back(ConstraintSegment{mi, q, w});
}

} // namespace

std::vector<Point> sliverSteiner(const Triangulation &mesh, double minAngleDeg)
{
  std::set<std::pair<std::int64_t, std::int64_t>> seen; // dedup by (x,y)
  std::vector<Point> out;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    if (minAngle(a, b, c) >= minAngleDeg)
    {
      continue;
    }
    const Point m = longestEdgeMid(a, b, c);
    if (seen.insert({m.x, m.y}).second)
    {
      out.push_back(m);
    }
  }
  return out;
}

int sliverCount(const Triangulation &mesh, double minAngleDeg)
{
  int n = 0;
  for (const Triangle &t : mesh.triangles)
  {
    n += minAngle(mesh.vertices[static_cast<std::size_t>(t.a)], mesh.vertices[static_cast<std::size_t>(t.b)],
                  mesh.vertices[static_cast<std::size_t>(t.c)]) < minAngleDeg
             ? 1 // is sliver
             : 0;
  }
  return n;
}

std::map<std::pair<int, int>, int> buildConstraintMap(const std::vector<ConstraintSegment> &cs)
{
  std::map<std::pair<int, int>, int> m; // (min,max index) → constraint index
  for (int i = 0; i < static_cast<int>(cs.size()); ++i)
  {
    m[{std::min(cs[static_cast<std::size_t>(i)].u, cs[static_cast<std::size_t>(i)].v),
       std::max(cs[static_cast<std::size_t>(i)].u, cs[static_cast<std::size_t>(i)].v)}] = i;
  }
  return m;
}

CdtInput refineSliverConstraints(const CdtInput &in, const Triangulation &mesh, double minAngleDeg)
{
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  CdtInput out = in;
  std::set<std::pair<int, int>> done;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    if (minAngle(a, b, c) >= minAngleDeg)
    {
      continue;
    }
    const std::pair<int, int> e = longestEdgeIdx(t, mesh.vertices);
    const std::pair<int, int> key{std::min(e.first, e.second), std::max(e.first, e.second)};
    const auto it = cmap.find(key);
    if (it == cmap.end() || done.count(key) > 0 || out.constraints[static_cast<std::size_t>(it->second)].wall)
    {
      continue; // not contour / already split / wall
    }
    done.insert(key);
    splitConstraint(out, it->second, e.first, e.second);
  }
  return out;
}

// Add floating midpoint node of edge (p,q) if position free. Z — placeholder (average of ends).
void addFloatingMid(CdtInput &out, std::set<std::pair<std::int64_t, std::int64_t>> &occupied, const CdtInput &in, int p,
                    int q)
{
  const std::size_t pu = static_cast<std::size_t>(p);
  const std::size_t qu = static_cast<std::size_t>(q);
  const Point m{(in.nodes[pu].x + in.nodes[qu].x) / 2, (in.nodes[pu].y + in.nodes[qu].y) / 2};
  if (occupied.insert({m.x, m.y}).second)
  {
    out.nodes.push_back(m);
    out.depth.push_back((in.depth[pu] + in.depth[qu]) / 2.0); // floating placeholder (Z from geomorph line — later)
    out.wallNode.push_back(false);
  }
}

CdtInput refineSliversInterior(const CdtInput &in, const Triangulation &mesh, double minAngleDeg)
{
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  std::set<std::pair<std::int64_t, std::int64_t>> occupied;
  for (const Point &p : in.nodes)
  {
    occupied.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (const Triangle &t : mesh.triangles)
  {
    const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
    const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
    const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
    const std::pair<int, int> e = longestEdgeIdx(t, mesh.vertices);
    if (minAngle(a, b, c) < minAngleDeg && cmap.count({std::min(e.first, e.second), std::max(e.first, e.second)}) == 0)
    {
      addFloatingMid(out, occupied, in, e.first, e.second);
    }
  }
  return out;
}

// Vertex → indices of incident sliver faces.
std::vector<std::vector<int>> sliverIncidence(const Triangulation &mesh, double minAngleDeg)
{
  std::vector<std::vector<int>> inc(mesh.vertices.size());
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (minAngle(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
                 mesh.vertices[static_cast<std::size_t>(tr.c)]) < minAngleDeg)
    {
      inc[static_cast<std::size_t>(tr.a)].push_back(t);
      inc[static_cast<std::size_t>(tr.b)].push_back(t);
      inc[static_cast<std::size_t>(tr.c)].push_back(t);
    }
  }
  return inc;
}

bool inTri(const Point &a, const Point &b, const Point &c, const Point &p)
{
  const int o1 = orient2d(a, b, p);
  const int o2 = orient2d(b, c, p);
  const int o3 = orient2d(c, a, p);
  return (o1 >= 0 && o2 >= 0 && o3 >= 0) || (o1 <= 0 && o2 <= 0 && o3 <= 0);
}

// Barycentric weights of point p in face t (wa,wb,wc; sum=1). Weight OPPOSITE edge ∝ distance to it.
std::array<double, 3> baryWeights(const Triangle &t, const Triangulation &mesh, const Point &p)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  const auto cr = [](const Point &u, const Point &v, const Point &w)
  {
    return static_cast<double>(v.x - u.x) * static_cast<double>(w.y - u.y) -
           static_cast<double>(v.y - u.y) * static_cast<double>(w.x - u.x);
  };
  const double area = cr(a, b, c);
  if (area == 0.0)
  {
    return {1.0 / 3, 1.0 / 3, 1.0 / 3};
  }
  return {cr(p, b, c) / area, cr(a, p, c) / area, cr(a, b, p) / area};
}

// Is point (weights w) pressed to CONSTRAINED edge of face t? Weight opposite edge < margin = close (edge
// bc↔w[0], ca↔w[1], ab↔w[2]). Author invariant: don't approach fixed edges closely (zone/Z unstable).
bool nearConstraint(const Triangle &t, const std::map<std::pair<int, int>, int> &cmap, const std::array<double, 3> &w,
                    double margin)
{
  const auto con = [&](int u, int v) { return cmap.count({std::min(u, v), std::max(u, v)}) > 0; };
  return (con(t.b, t.c) && w[0] < margin) || (con(t.c, t.a) && w[1] < margin) || (con(t.a, t.b) && w[2] < margin);
}

// Integer centroid of unique vertices in sliver fan.
Point fanCentroid(const Triangulation &mesh, const std::vector<int> &tris)
{
  std::set<int> verts;
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    verts.insert(tr.a);
    verts.insert(tr.b);
    verts.insert(tr.c);
  }
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const int w : verts)
  {
    sx += mesh.vertices[static_cast<std::size_t>(w)].x;
    sy += mesh.vertices[static_cast<std::size_t>(w)].y;
  }
  const auto n = static_cast<std::int64_t>(verts.size());
  return Point{sx / n, sy / n};
}

// Fan center: centroid of fan vertices, IF it's INSIDE fan face AND NOT pressed to its constrained edge.
// Then invariant "not outside/close to fixed edge" holds, Z = P1 of that face (on surface). Else nullopt.
std::optional<std::pair<Point, double>> fanCenter(const Triangulation &mesh, const CdtInput &in,
                                                  const std::vector<int> &tris,
                                                  const std::map<std::pair<int, int>, int> &cmap, double margin)
{
  const Point ctr = fanCentroid(mesh, tris);
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], ctr))
    {
      continue;
    }
    const std::array<double, 3> w = baryWeights(tr, mesh, ctr);
    if (nearConstraint(tr, cmap, w, margin))
    {
      return std::nullopt; // pressed to fixed edge → don't insert
    }
    return std::make_pair(ctr, w[0] * in.depth[static_cast<std::size_t>(tr.a)] +
                                   w[1] * in.depth[static_cast<std::size_t>(tr.b)] +
                                   w[2] * in.depth[static_cast<std::size_t>(tr.c)]);
  }
  return std::nullopt;
}

CdtInput refineSliverFans(const CdtInput &in, const Triangulation &mesh, double minAngleDeg, int minSliverTris,
                          double kMargin)
{
  const std::vector<std::vector<int>> inc = sliverIncidence(mesh, minAngleDeg);
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  std::set<std::pair<std::int64_t, std::int64_t>> occupied;
  for (const Point &p : in.nodes)
  {
    occupied.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (std::size_t v = 0; v < inc.size(); ++v)
  {
    if (static_cast<int>(inc[v].size()) < minSliverTris)
    {
      continue; // not a "fan" — too few slivers at vertex
    }
    const std::optional<std::pair<Point, double>> c = fanCenter(mesh, in, inc[v], cmap, kMargin);
    if (c && occupied.insert({c->first.x, c->first.y}).second)
    {
      out.nodes.push_back(c->first);
      out.depth.push_back(c->second); // Z = P1 of current surface at point (bracket-valid, not invented)
      out.wallNode.push_back(false);
    }
  }
  return out;
}

// Iterative fan refinement: each pass {refineSliverFans → rebuild CDT} works on NEW mesh (after retriangulation
// new fans arise). Stop: maxPasses reached OR no nodes added (fixed point). Rebuilds CDT inside (needs
// delaunayConstrained). Deterministic. Source: iterative Delaunay refinement (Ruppert 1995) — grid-safe variant
// (fan center instead of circumcenter, no constructed points).
CdtInput refineSliverFansIter(const CdtInput &in, double minAngleDeg, int minSliverTris, double kMargin, int maxPasses)
{
  CdtInput cur = in;
  for (int pass = 0; pass < maxPasses; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    CdtInput next = refineSliverFans(cur, ct.mesh, minAngleDeg, minSliverTris, kMargin);
    if (next.nodes.size() == cur.nodes.size())
    {
      break; // fixed point: no new centers inserted
    }
    cur = std::move(next);
  }
  return cur;
}
// --- 077: unified cluster-refinement of depth-spanning slivers -----------------------------------------------

namespace
{

// Context of one cluster-refinement pass: occupied positions, split constraint indices, margin.
struct ClusterCtx
{
  std::set<std::pair<std::int64_t, std::int64_t>> occ;
  std::set<int> splitDone;
};

constexpr double kSpanEps = 1e-3; // face vertex depth span > kSpanEps ⇒ depth-spanning (not flat)

// Vertex depth span of face t (max−min by in.depth). >0 ⇒ gradient present (depth-spanning).
double triDepthSpan(const Triangle &t, const CdtInput &in)
{
  const double da = in.depth[static_cast<std::size_t>(t.a)];
  const double db = in.depth[static_cast<std::size_t>(t.b)];
  const double dc = in.depth[static_cast<std::size_t>(t.c)];
  return std::max({da, db, dc}) - std::min({da, db, dc});
}

bool isSpanningSliver(const Triangle &t, const Triangulation &mesh, const CdtInput &in, double minAngleDeg)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  return minAngle(a, b, c) < minAngleDeg && triDepthSpan(t, in) > kSpanEps;
}

// Vertex index of face with SMALLEST angle — sharp "tip" of sliver.
int minAngleVertex(const Triangle &t, const Triangulation &mesh)
{
  const Point &a = mesh.vertices[static_cast<std::size_t>(t.a)];
  const Point &b = mesh.vertices[static_cast<std::size_t>(t.b)];
  const Point &c = mesh.vertices[static_cast<std::size_t>(t.c)];
  const double aa = angleAt(a, b, c);
  const double ab = angleAt(b, c, a);
  const double ac = angleAt(c, a, b);
  if (aa <= ab && aa <= ac)
  {
    return t.a;
  }
  return (ab <= ac) ? t.b : t.c;
}

// Mask: vertex is endpoint of some CONSTRAINED edge (contour/wall) ⇒ "on fixed edge."
std::vector<bool> fixedVertexMask(const CdtInput &in, std::size_t nv)
{
  std::vector<bool> mask(nv, false);
  for (const ConstraintSegment &c : in.constraints)
  {
    mask[static_cast<std::size_t>(c.u)] = true;
    mask[static_cast<std::size_t>(c.v)] = true;
  }
  return mask;
}

// Vertex → indices of incident DEPTH-SPANNING slivers where vertex is APEX (sharp min-angle tip).
// Sliver has exactly one owner (its apex) → one center per fan, no triple processing (once per vertex).
// AUTHOR RULE: apex on fixed edge ⇒ pressed to contour, leave alone (no bloat cascade).
std::vector<std::vector<int>> spanningSliverIncidence(const Triangulation &mesh, const CdtInput &in,
                                                      const std::vector<bool> &fixedVert, double minAngleDeg)
{
  std::vector<std::vector<int>> inc(mesh.vertices.size());
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!isSpanningSliver(tr, mesh, in, minAngleDeg))
    {
      continue;
    }
    const int apex = minAngleVertex(tr, mesh);
    if (fixedVert[static_cast<std::size_t>(apex)])
    {
      continue; // sharp tip on contour/wall → leave alone
    }
    inc[static_cast<std::size_t>(apex)].push_back(t); // owner = apex, exactly one
  }
  return inc;
}

// Direction-bisector from vertex-apex v into face tr (angle in [0,360) degrees). For angular ordering of
// incident slivers: angle-adjacent fans grouped, separated — cut.
double apexAngleDeg(const Triangulation &mesh, int v, const Triangle &tr)
{
  const Point &p = mesh.vertices[static_cast<std::size_t>(v)];
  std::int64_t sx = 0;
  std::int64_t sy = 0;
  for (const int w : {tr.a, tr.b, tr.c})
  {
    if (w == v)
    {
      continue;
    }
    sx += mesh.vertices[static_cast<std::size_t>(w)].x - p.x;
    sy += mesh.vertices[static_cast<std::size_t>(w)].y - p.y;
  }
  const double ang = std::atan2(static_cast<double>(sy), static_cast<double>(sx)) * 180.0 / kPi;
  return ang < 0.0 ? ang + 360.0 : ang;
}

// Clusters of slivers incident to vertex v: order by apex-angle, cut where gap > maxSpanDeg.
// Each cluster — angle-adjacent group (fan); large angular gap ⇒ separate clusters (singles).
std::vector<std::vector<int>> angularClusters(const Triangulation &mesh, int v, const std::vector<int> &tris,
                                              double maxSpanDeg)
{
  std::vector<std::pair<double, int>> byAngle;
  byAngle.reserve(tris.size());
  for (const int t : tris)
  {
    byAngle.emplace_back(apexAngleDeg(mesh, v, mesh.triangles[static_cast<std::size_t>(t)]), t);
  }
  std::sort(byAngle.begin(), byAngle.end());
  std::vector<std::vector<int>> out;
  for (std::size_t i = 0; i < byAngle.size(); ++i)
  {
    if (i == 0 || byAngle[i].first - byAngle[i - 1].first > maxSpanDeg)
    {
      out.emplace_back();
    }
    out.back().push_back(byAngle[i].second);
  }
  return out;
}

// Unique vertices of sliver cluster.
std::set<int> clusterVerts(const Triangulation &mesh, const std::vector<int> &tris)
{
  std::set<int> verts;
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    verts.insert({tr.a, tr.b, tr.c});
  }
  return verts;
}

// Circumcenter of face in double, rounded to nearest integer grid (snap ≤√2/2 < 1 cell, v2-relax).
// For single (N=1) sliver: centroid would land on long edge, circumcenter equidistant from 3 vertices.
std::optional<Point> circumcenterSnapped(const Point &a, const Point &b, const Point &c)
{
  const double ax = static_cast<double>(a.x);
  const double ay = static_cast<double>(a.y);
  const double bx = static_cast<double>(b.x);
  const double by = static_cast<double>(b.y);
  const double cx = static_cast<double>(c.x);
  const double cy = static_cast<double>(c.y);
  const double d = 2.0 * (ax * (by - cy) + bx * (cy - ay) + cx * (ay - by));
  if (std::fabs(d) < 1e-9)
  {
    return std::nullopt; // degenerate face
  }
  const double a2 = ax * ax + ay * ay;
  const double b2 = bx * bx + by * by;
  const double c2 = cx * cx + cy * cy;
  const double ux = (a2 * (by - cy) + b2 * (cy - ay) + c2 * (ay - by)) / d;
  const double uy = (a2 * (cx - bx) + b2 * (ax - cx) + c2 * (bx - ax)) / d;
  return Point{static_cast<std::int64_t>(std::llround(ux)), static_cast<std::int64_t>(std::llround(uy))};
}

constexpr double kOffCenter = 1.5; // proxy "local scale × k" (ours, JOURNEY §46)

// Midpoint of SHORTEST edge of face + length of LONGEST (local scale L for off-center).
std::pair<Point, double> shortMidLongLen(const Point &a, const Point &b, const Point &c)
{
  const std::array<std::pair<Point, Point>, 3> e = {{{a, b}, {b, c}, {c, a}}};
  double shortLen = 1e300;
  double maxLen = 0.0;
  Point mid{};
  for (const std::pair<Point, Point> &pr : e)
  {
    const double len =
        std::hypot(static_cast<double>(pr.first.x - pr.second.x), static_cast<double>(pr.first.y - pr.second.y));
    maxLen = std::max(maxLen, len);
    if (len < shortLen)
    {
      shortLen = len;
      mid = Point{(pr.first.x + pr.second.x) / 2, (pr.first.y + pr.second.y) / 2};
    }
  }
  return {mid, maxLen};
}

// off-center (Üngör 2009, DECISIONS): circumcenter BOUND to local scale L (length of long edge ≈ contour step).
// Move point along ray mid(short edge)→cc, NOT beyond k·L → edge shorter than local step won't appear → no new
// fan cascade. Snap to grid. Proxy L×k — ours (JOURNEY §46).
std::optional<Point> offCenterSnapped(const Point &a, const Point &b, const Point &c, double k)
{
  const std::optional<Point> cc = circumcenterSnapped(a, b, c);
  if (!cc)
  {
    return std::nullopt;
  }
  const std::pair<Point, double> sm = shortMidLongLen(a, b, c);
  const double dx = static_cast<double>(cc->x - sm.first.x);
  const double dy = static_cast<double>(cc->y - sm.first.y);
  const double dist = std::hypot(dx, dy);
  if (dist < 1.0 || sm.second <= 0.0)
  {
    return cc;
  }
  const double t = std::min(1.0, k * sm.second / dist);
  return Point{static_cast<std::int64_t>(std::llround(static_cast<double>(sm.first.x) + t * dx)),
               static_cast<std::int64_t>(std::llround(static_cast<double>(sm.first.y) + t * dy))};
}

} // namespace

namespace
{

// Surface Z at point p (barycentric in face t), CLAMPED to [min,max] of face vertex depths (bracket-invariant:
// 12 stays in 10–15). Clamp source: interpolation inside face is in range anyway, clamp is safeguard.
double bracketZ(const Triangle &t, const Triangulation &mesh, const CdtInput &in, const Point &p)
{
  const std::array<double, 3> w = baryWeights(t, mesh, p);
  const double da = in.depth[static_cast<std::size_t>(t.a)];
  const double db = in.depth[static_cast<std::size_t>(t.b)];
  const double dc = in.depth[static_cast<std::size_t>(t.c)];
  const double z = w[0] * da + w[1] * db + w[2] * dc;
  return std::min(std::max(z, std::min({da, db, dc})), std::max({da, db, dc}));
}

// Encroachment (Ruppert): does p fall in diametral circle of segment (s,e)? Point inside ⇔ angle at p obtuse
// ⇔ dot(s−p, e−p) < 0. On circle boundary (=0) count as encroached (conservative). Integer (exact).
bool encroaches(const Point &s, const Point &e, const Point &p)
{
  const std::int64_t dx1 = s.x - p.x;
  const std::int64_t dy1 = s.y - p.y;
  const std::int64_t dx2 = e.x - p.x;
  const std::int64_t dy2 = e.y - p.y;
  return static_cast<__int128>(dx1) * dx2 + static_cast<__int128>(dy1) * dy2 <= 0;
}

// First CONSTRAINED subsegment whose diametral circle covers p (encroached). −1 ⇒ none.
// Traversal by indices (determinism). Segment ends from in.nodes (= mesh.vertices by indices).
int encroachedConstraint(const CdtInput &in, const Point &p)
{
  for (int i = 0; i < static_cast<int>(in.constraints.size()); ++i)
  {
    const ConstraintSegment &cs = in.constraints[static_cast<std::size_t>(i)];
    if (encroaches(in.nodes[static_cast<std::size_t>(cs.u)], in.nodes[static_cast<std::size_t>(cs.v)], p))
    {
      return i;
    }
  }
  return -1;
}

// Cluster face containing p AND not pressed to its constrained edge (margin). Else −1.
int containingFace(const Triangulation &mesh, const std::vector<int> &tris,
                   const std::map<std::pair<int, int>, int> &cmap, const Point &p, double margin)
{
  for (const int t : tris)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], p))
    {
      continue;
    }
    if (nearConstraint(tr, cmap, baryWeights(tr, mesh, p), margin))
    {
      return -1; // pressed to fixed edge → don't insert
    }
    return t;
  }
  return -1;
}

// Face of ENTIRE mesh containing p and not pressed to constraint (margin). For N=1 circumcenter goes BEYOND
// thin face (Ruppert) — find fat face it lands in. Traversal by indices (determinism). −1 ⇒ not found/pressed.
int containingFaceGlobal(const Triangulation &mesh, const std::map<std::pair<int, int>, int> &cmap, const Point &p,
                         double margin)
{
  for (int t = 0; t < static_cast<int>(mesh.triangles.size()); ++t)
  {
    const Triangle &tr = mesh.triangles[static_cast<std::size_t>(t)];
    if (!inTri(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
               mesh.vertices[static_cast<std::size_t>(tr.c)], p))
    {
      continue;
    }
    return nearConstraint(tr, cmap, baryWeights(tr, mesh, p), margin) ? -1 : t;
  }
  return -1;
}

// Face for cluster center: for fan (N≥2) — inside cluster itself; for single (N=1, circumcenter beyond
// thin face) — over entire mesh. Split preserves fan cheapness and finds fat face for single.
int faceForCenter(const Triangulation &mesh, const std::vector<int> &cluster,
                  const std::map<std::pair<int, int>, int> &cmap, const Point &p, double margin)
{
  if (cluster.size() >= 2)
  {
    return containingFace(mesh, cluster, cmap, p, margin);
  }
  return containingFaceGlobal(mesh, cmap, p, margin);
}

// Cluster center candidate: vertex centroid at N≥2; circumcenter+snap of sole face at N=1.
std::optional<Point> clusterCenter(const Triangulation &mesh, const std::vector<int> &tris)
{
  if (tris.size() >= 2)
  {
    const std::set<int> verts = clusterVerts(mesh, tris);
    std::int64_t sx = 0;
    std::int64_t sy = 0;
    for (const int w : verts)
    {
      sx += mesh.vertices[static_cast<std::size_t>(w)].x;
      sy += mesh.vertices[static_cast<std::size_t>(w)].y;
    }
    const auto n = static_cast<std::int64_t>(verts.size());
    return Point{sx / n, sy / n};
  }
  const Triangle &tr = mesh.triangles[static_cast<std::size_t>(tris.front())];
  return offCenterSnapped(mesh.vertices[static_cast<std::size_t>(tr.a)], mesh.vertices[static_cast<std::size_t>(tr.b)],
                          mesh.vertices[static_cast<std::size_t>(tr.c)], kOffCenter);
}

// Add integer node p with bracket-Z (z computed in caller by face) if position free. true ⇒ inserted.
bool addCenterNode(CdtInput &out, std::set<std::pair<std::int64_t, std::int64_t>> &occ, const Point &p, double z)
{
  if (!occ.insert({p.x, p.y}).second)
  {
    return false;
  }
  out.nodes.push_back(p);
  out.depth.push_back(z);
  out.wallNode.push_back(false);
  return true;
}

} // namespace

int spanningSliverCount(const Triangulation &mesh, const CdtInput &in, double minAngleDeg)
{
  int n = 0;
  for (const Triangle &t : mesh.triangles)
  {
    n += isSpanningSliver(t, mesh, in, minAngleDeg) ? 1 : 0;
  }
  return n;
}

namespace
{

// Immutable view of mesh/input/constraint-map/margin for one pass — to avoid lugging 3-4 const-arguments.
struct RefineView
{
  const Triangulation &mesh;
  const CdtInput &in;
  const std::map<std::pair<int, int>, int> &cmap;
  double margin;
};

// Response to one cluster: insert center (centroid/circumcenter) OR split subsegment on encroachment.
void processCluster(CdtInput &out, const RefineView &rv, const std::vector<int> &cluster, ClusterCtx &ctx)
{
  const std::optional<Point> p = clusterCenter(rv.mesh, cluster);
  if (!p)
  {
    return;
  }
  if (encroachedConstraint(rv.in, *p) >= 0)
  {
    return; // EXPERIMENT: don't split contour on encroachment (don't scatter points on contour) → check bloat
  }
  const int face = faceForCenter(rv.mesh, cluster, rv.cmap, *p, rv.margin);
  if (face >= 0)
  {
    addCenterNode(out, ctx.occ, *p, bracketZ(rv.mesh.triangles[static_cast<std::size_t>(face)], rv.mesh, rv.in, *p));
  }
}

} // namespace

CdtInput refineSliverClusters(const CdtInput &in, const Triangulation &mesh, double minAngleDeg, double maxSpanDeg,
                              double kMargin)
{
  const std::vector<bool> fixedVert = fixedVertexMask(in, mesh.vertices.size());
  const std::vector<std::vector<int>> inc = spanningSliverIncidence(mesh, in, fixedVert, minAngleDeg);
  const std::map<std::pair<int, int>, int> cmap = buildConstraintMap(in.constraints);
  const RefineView rv{mesh, in, cmap, kMargin};
  ClusterCtx ctx;
  for (const Point &p : in.nodes)
  {
    ctx.occ.insert({p.x, p.y});
  }
  CdtInput out = in;
  for (std::size_t v = 0; v < inc.size(); ++v)
  {
    if (inc[v].empty())
    {
      continue;
    }
    for (const std::vector<int> &cluster : angularClusters(mesh, static_cast<int>(v), inc[v], maxSpanDeg))
    {
      processCluster(out, rv, cluster, ctx);
    }
  }
  return out;
}

CdtInput refineSliverClustersIter(const CdtInput &in, double minAngleDeg, double maxSpanDeg, double kMargin,
                                  int maxPasses)
{
  CdtInput cur = in;
  for (int pass = 0; pass < maxPasses; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    CdtInput next = refineSliverClusters(cur, ct.mesh, minAngleDeg, maxSpanDeg, kMargin);
    if (next.nodes.size() == cur.nodes.size() && next.constraints.size() == cur.constraints.size())
    {
      break; // fixed point: no centers, no splits
    }
    cur = std::move(next);
  }
  return cur;
}

} // namespace leadline
