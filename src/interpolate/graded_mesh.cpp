#include "interpolate/graded_mesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <numeric>
#include <optional>
#include <set>
#include <utility>

#include "dcel_ops.h"
#include "geomorph/segment_index.h"
#include "grid.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "log.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;

constexpr double kGrading = 0.25;            // growth of the cell per metre of distance from a fine place
constexpr double kMaxRadius = 0.75;          // circumradius by cell size; 0.577 is equilateral
constexpr double kMaxRadiusEdge = 1.4142136; // circumradius by shortest edge: no angle under 20.7 degrees
constexpr double kSegmentClearance = 0.35;   // of the cell or the segment, whichever is shorter
constexpr double kLongSegment = 2.0;         // by the cell that grows from the thin triangle to it
constexpr int kMaxRounds = 24;
constexpr std::size_t kWorthwhile = 100; // a round that adds less than one vertex in so many is the last

double distance(const Vec2 &a, const Vec2 &b) { return std::hypot(a[0] - b[0], a[1] - b[1]); }

double distanceToSegment(const Vec2 &p, const Vec2 &a, const Vec2 &b)
{
  const double dx = b[0] - a[0];
  const double dy = b[1] - a[1];
  const double len2 = dx * dx + dy * dy;
  const double t = len2 > 0.0 ? std::clamp(((p[0] - a[0]) * dx + (p[1] - a[1]) * dy) / len2, 0.0, 1.0) : 0.0;
  return distance(p, {a[0] + t * dx, a[1] + t * dy});
}

struct FineSpot
{
  Vec2 at{};
  double cellM = 0.0;
};

struct Circle
{
  Vec2 centre{};
  double radius = std::numeric_limits<double>::infinity();
};

Circle circumcircle(const Vec2 &a, const Vec2 &b, const Vec2 &c)
{
  const double bx = b[0] - a[0];
  const double by = b[1] - a[1];
  const double cx = c[0] - a[0];
  const double cy = c[1] - a[1];
  const double d = 2.0 * (bx * cy - by * cx);
  if (std::abs(d) < 1e-12)
  {
    return {};
  }
  const double b2 = bx * bx + by * by;
  const double c2 = cx * cx + cy * cy;
  const double ux = (cy * b2 - by * c2) / d;
  const double uy = (bx * c2 - cx * b2) / d;
  return {{a[0] + ux, a[1] + uy}, std::hypot(ux, uy)};
}

// A triangle that wants a vertex, and how badly.
struct Wish
{
  int face = -1;
  double weight = 0.0;
  double cellM = 0.0;
  Point at{}; // the sum of its corners: the faces have no order of their own
};

std::pair<std::int64_t, std::int64_t> placeOf(const Point &p) { return {p.x, p.y}; }

// Vertices that are near one another come near one another (Morton 1966): the solver goes through them in this order.
void sortByPlace(std::vector<GradedVertex> &v)
{
  std::int64_t left = std::numeric_limits<std::int64_t>::max();
  std::int64_t low = left;
  for (const GradedVertex &g : v)
  {
    left = std::min(left, g.pos.x);
    low = std::min(low, g.pos.y);
  }
  const auto spread = [](std::uint64_t n)
  {
    std::uint64_t out = 0;
    for (unsigned bit = 0; bit < 32; ++bit)
    {
      out |= ((n >> bit) & 1U) << (2 * bit);
    }
    return out;
  };
  std::vector<std::pair<std::uint64_t, GradedVertex>> keyed;
  keyed.reserve(v.size());
  for (const GradedVertex &g : v)
  {
    keyed.emplace_back(spread(static_cast<std::uint64_t>(g.pos.x - left)) |
                           (spread(static_cast<std::uint64_t>(g.pos.y - low)) << 1U),
                       g);
  }
  std::sort(keyed.begin(), keyed.end(), [](const auto &a, const auto &b)
            { return a.first != b.first ? a.first < b.first : placeOf(a.second.pos) < placeOf(b.second.pos); });
  std::transform(keyed.begin(), keyed.end(), v.begin(), [](const auto &k) { return k.second; });
}

std::optional<Point> segmentMiddle(Point a, Point b)
{
  if (placeOf(b) < placeOf(a))
    std::swap(a, b);
  const auto dx = b.x - a.x;
  const auto dy = b.y - a.y;
  const auto steps = std::gcd(dx, dy);
  if (steps <= 1)
    return std::nullopt;
  const auto mid = steps / 2;
  return Point{a.x + mid * (dx / steps), a.y + mid * (dy / steps)};
}

class GradedMesher
{
public:
  explicit GradedMesher(const GradedMeshInput &in)
      : in_(in), q_(*in.quant), baseDcel_(buildDcel(in.baseTin->ct)), nodes_(in.base->nodes),
        baseFace_(in.base->nodes.size(), -1), constraints_(in.base->constraints), charted_(in.base->nodes.size(), -1),
        taken_(strip_detail::nodeKeySet(in.base->nodes))
  {
    for (std::size_t f = 0; f < in.baseTin->ct.mesh.triangles.size(); ++f)
    {
      const Triangle &t = in.baseTin->ct.mesh.triangles[f];
      for (const int v : {t.a, t.b, t.c})
      {
        baseFace_[static_cast<std::size_t>(v)] = static_cast<int>(f);
      }
    }
    for (const FinePlace &f : in.fine)
    {
      fine_.push_back({world(f.at), f.cellM});
    }
    std::sort(fine_.begin(), fine_.end(), [](const FineSpot &a, const FineSpot &b) { return a.at < b.at; });
    for (std::size_t i = 0; i < nodes_.size(); ++i)
    {
      cellM_.push_back(cellAt(nodes_[i], baseFace_[i]));
    }
  }

  GradedMesh run()
  {
    splitRim();
    int rounds = 0;
    while (rounds < kMaxRounds && refineOnce())
    {
      ++rounds;
    }
    GradedMesh out;
    for (std::size_t i = in_.base->nodes.size(); i < nodes_.size(); ++i)
    {
      (charted_[i] < 0 ? out.free : out.onLines).push_back({nodes_[i], baseFace_[i], charted_[i]});
    }
    sortByPlace(out.free);
    sortByPlace(out.onLines);
    out.constraints = renumbered(out.onLines);
    LL_LOG("MESH", "fine_places=%zu vertices=%zu on_lines=%zu rounds=%d", fine_.size(), out.free.size(),
           out.onLines.size(), rounds);
    return out;
  }

private:
  Vec2 world(const Point &p) const { return {q_.toWorldX(p.x), q_.toWorldY(p.y)}; }
  Vec2 worldOf(int node) const { return world(nodes_[static_cast<std::size_t>(node)]); }
  bool full() const
  {
    return in_.maxVertices > 0 && nodes_.size() >= in_.base->nodes.size() + static_cast<std::size_t>(in_.maxVertices);
  }

  // The constraints, with the vertices on lines numbered in the order of `onLines` after the charted nodes.
  std::vector<ConstraintSegment> renumbered(const std::vector<GradedVertex> &onLines) const
  {
    std::map<std::pair<std::int64_t, std::int64_t>, int> number;
    for (const GradedVertex &v : onLines)
    {
      number.emplace(placeOf(v.pos), static_cast<int>(in_.base->nodes.size() + number.size()));
    }
    const auto of = [&](int node)
    {
      const auto i = static_cast<std::size_t>(node);
      return charted_[i] < 0 ? node : number.at(placeOf(nodes_[i]));
    };
    std::vector<ConstraintSegment> out = constraints_;
    for (ConstraintSegment &c : out)
    {
      c.u = of(c.u);
      c.v = of(c.v);
    }
    return out;
  }

  // The cell that the fine places allow; `best` is the size without them.
  double fineCell(const Vec2 &p, double best) const
  {
    const auto from =
        std::lower_bound(fine_.begin(), fine_.end(), p[0], [](const FineSpot &s, double x) { return s.at[0] < x; });
    const auto offer = [&best, &p](const FineSpot &s)
    { best = std::min(best, std::max(s.cellM, kGrading * distance(s.at, p))); };
    for (auto it = from; it != fine_.end() && kGrading * (it->at[0] - p[0]) < best; ++it)
    {
      offer(*it);
    }
    for (auto it = from; it != fine_.begin() && kGrading * (p[0] - std::prev(it)->at[0]) < best; --it)
    {
      offer(*std::prev(it));
    }
    return best;
  }

  double cellAt(const Point &p, int baseFace) const
  {
    if (baseFace < 0) // a node of no triangle
    {
      return std::numeric_limits<double>::infinity();
    }
    const Triangle &t = in_.baseTin->ct.mesh.triangles[static_cast<std::size_t>(baseFace)];
    const std::vector<Point> &v = in_.baseTin->ct.mesh.vertices;
    const std::vector<double> &s = *in_.spacingM;
    const auto a = static_cast<std::size_t>(t.a);
    const auto b = static_cast<std::size_t>(t.b);
    const auto c = static_cast<std::size_t>(t.c);
    const double spacing = baryDepth(P1Triangle{v[a], v[b], v[c], s[a], s[b], s[c]}, p);
    return fineCell(world(p), std::max(1e-3, spacing / std::max(0.1, in_.cellsPerSpacing)));
  }

  bool add(const Point &p, int hint)
  {
    const int face = locateFace(baseDcel_, p, hint);
    return face >= 0 && !(*in_.land)[static_cast<std::size_t>(face)] && place(p, face);
  }

  // The rim of the triangulation is nobody's line. Left whole between two charted points it holds their depths in a
  // straight line beside the solved water, and the isobaths double back in the needles along it.
  void splitRim()
  {
    for (const HalfEdge &e : baseDcel_.halfEdges)
    {
      if (e.twin < 0 && !e.constrained && !e.wall && !(*in_.land)[static_cast<std::size_t>(e.face)])
      {
        splitRimEdge(nodes_[static_cast<std::size_t>(e.origin)],
                     nodes_[static_cast<std::size_t>(baseDcel_.halfEdges[static_cast<std::size_t>(e.next)].origin)],
                     e.face);
      }
    }
  }

  // The new vertices lie on a bow, a few grid steps outside: rounded to the grid on the straight line itself, some
  // would fall inside and leave the needle that they are to take away.
  void splitRimEdge(Point a, Point b, int face)
  {
    constexpr double kBow = 2.0;       // grid steps by which each vertex stands out from its neighbours
    constexpr double kFlatness = 5e-3; // the bow by the length of the edge, at the most
    const auto dx = static_cast<double>(b.x - a.x);
    const auto dy = static_cast<double>(b.y - a.y);
    const double length = std::hypot(dx, dy);
    const Point mid{a.x + (b.x - a.x) / 2, a.y + (b.y - a.y) / 2};
    const double cell = (cellAt(a, face) + cellAt(mid, face) + cellAt(b, face)) / 3.0;
    const double pieces =
        std::min(std::round(distance(world(a), world(b)) / cell), std::sqrt(4.0 * kFlatness * length / kBow));
    const int n = static_cast<int>(pieces);
    for (int i = 1; i < n && !full(); ++i)
    {
      const double t = static_cast<double>(i) / n;
      const double out = kBow * i * (n - i) / length; // the water is on the left
      place({a.x + std::llround(t * dx + out * dy), a.y + std::llround(t * dy - out * dx)}, face);
    }
  }

  // `face` is the face of the chart that tells the depth and the spacing there.
  bool place(const Point &p, int face)
  {
    if (!taken_.insert({p.x, p.y}).second)
    {
      return false;
    }
    nodes_.push_back(p);
    baseFace_.push_back(face);
    cellM_.push_back(cellAt(p, face));
    charted_.push_back(-1);
    return true;
  }

  struct Round
  {
    ConstrainedTriangulation ct;
    Dcel dcel;
    std::vector<char> claimed;
    std::vector<int> stamp;                                           // the face was looked at for this wish
    std::map<std::pair<int, int>, std::vector<std::size_t>> segments; // constraints by their ends
  };

  // Where a vertex may go: the faces it would replace, or else the half-edge that is in its way, if one is.
  struct Site
  {
    std::vector<int> cavity;
    int barrier = -1;
  };

  Vec2 cornerOf(const Round &r, int he) const { return worldOf(r.dcel.halfEdges[static_cast<std::size_t>(he)].origin); }

  std::optional<Wish> wishOf(const Round &r, int f) const
  {
    const Triangle &t = r.ct.mesh.triangles[static_cast<std::size_t>(f)];
    const Point &a = nodes_[static_cast<std::size_t>(t.a)];
    const Point &b = nodes_[static_cast<std::size_t>(t.b)];
    const Point &c = nodes_[static_cast<std::size_t>(t.c)];
    const Point mid{(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3};
    const int last = std::max({t.a, t.b, t.c}); // a free corner knows its place on the chart
    const int face = locateFace(baseDcel_, mid, baseFace_[static_cast<std::size_t>(last)]);
    if (face < 0 || (*in_.land)[static_cast<std::size_t>(face)])
    {
      return std::nullopt;
    }
    const Vec2 pa = world(a);
    const Vec2 pb = world(b);
    const Vec2 pc = world(c);
    const double radius = circumcircle(pa, pb, pc).radius;
    const double shortest = std::min({distance(pa, pb), distance(pb, pc), distance(pc, pa)});
    const double cell = (cellM_[static_cast<std::size_t>(t.a)] + cellM_[static_cast<std::size_t>(t.b)] +
                         cellM_[static_cast<std::size_t>(t.c)]) /
                        3.0;
    const double weight = std::max(radius / (kMaxRadius * cell), radius / (kMaxRadiusEdge * shortest));
    return weight > 1.0 ? std::optional<Wish>({f, weight, cell, {a.x + b.x + c.x, a.y + b.y + c.y}}) : std::nullopt;
  }

  // Walk from the wishing triangle to its circumcentre; -1 where a charted line or the rim is in the way.
  int walkTo(const Round &r, int face, const Point &p, int &barrier) const
  {
    for (std::size_t step = 0; step < 200; ++step)
    {
      int cross = -1;
      for (int he = 3 * face; he < 3 * face + 3 && cross < 0; ++he)
      {
        const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(he)];
        const int to = halfEdgeDest(r.dcel, he);
        if (orient2d(nodes_[static_cast<std::size_t>(e.origin)], nodes_[static_cast<std::size_t>(to)], p) < 0)
        {
          cross = he;
        }
      }
      if (cross < 0)
      {
        return face;
      }
      const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(cross)];
      if (isBarrier(e))
      {
        barrier = cross;
        return -1;
      }
      face = r.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
    }
    return -1;
  }

  bool holds(const Round &r, int face, const Vec2 &p) const
  {
    const Circle c = circumcircle(cornerOf(r, 3 * face), cornerOf(r, 3 * face + 1), cornerOf(r, 3 * face + 2));
    return distance(c.centre, p) < c.radius;
  }

  static bool isBarrier(const HalfEdge &e) { return e.constrained || e.wall || e.twin < 0; }

  bool crowds(const Round &r, int he, const Vec2 &p, double cellM) const
  {
    const Vec2 a = cornerOf(r, he);
    const Vec2 b = worldOf(halfEdgeDest(r.dcel, he));
    return distanceToSegment(p, a, b) < kSegmentClearance * std::min(distance(a, b), cellM);
  }

  // The faces a vertex at `p` would replace. Empty when one of them is spoken for in this round, or when the vertex
  // would come too near a charted line.
  std::vector<int> cavityOf(Round &r, int face, const Vec2 &p, const Wish &w, int &barrier) const
  {
    std::vector<int> cavity{face};
    r.stamp[static_cast<std::size_t>(face)] = w.face;
    for (std::size_t i = 0; i < cavity.size(); ++i)
    {
      const int f = cavity[i];
      for (int he = 3 * f; he < 3 * f + 3; ++he)
      {
        const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(he)];
        if (r.claimed[static_cast<std::size_t>(f)] != 0)
        {
          return {};
        }
        if (isBarrier(e) && crowds(r, he, p, w.cellM))
        {
          barrier = he;
          return {};
        }
        const int next = isBarrier(e) ? f : r.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
        if (r.stamp[static_cast<std::size_t>(next)] != w.face && holds(r, next, p))
        {
          r.stamp[static_cast<std::size_t>(next)] = w.face;
          cavity.push_back(next);
        }
      }
    }
    return cavity;
  }

  Site siteOf(Round &r, const Wish &w, const Point &p, const Vec2 &centre) const
  {
    Site out;
    const int face = walkTo(r, w.face, p, out.barrier);
    if (face >= 0)
    {
      out.cavity = cavityOf(r, face, centre, w, out.barrier);
    }
    return out;
  }

  // A segment of an isobath in open water. The shore is not one: the land beside it has the charted edge.
  bool isIsobath(const Round &r, const HalfEdge &e, int to) const
  {
    const auto dry = [&](int face)
    {
      const Triangle &t = r.ct.mesh.triangles[static_cast<std::size_t>(face)];
      const Point &a = nodes_[static_cast<std::size_t>(t.a)];
      const Point &b = nodes_[static_cast<std::size_t>(t.b)];
      const Point &c = nodes_[static_cast<std::size_t>(t.c)];
      const int at = locateFace(baseDcel_, {(a.x + b.x + c.x) / 3, (a.y + b.y + c.y) / 3},
                                baseFace_[static_cast<std::size_t>(std::max({t.a, t.b, t.c}))]);
      return at < 0 || (*in_.land)[static_cast<std::size_t>(at)];
    };
    return e.constrained && !e.wall && e.twin >= 0 && depthOf(e.origin) == depthOf(to) && !dry(e.face) &&
           !dry(r.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face);
  }

  int chartedOf(int node) const
  {
    const int c = charted_[static_cast<std::size_t>(node)];
    return c < 0 ? node : c;
  }
  double depthOf(int node) const { return in_.base->depth[static_cast<std::size_t>(chartedOf(node))]; }

  // Rounded to the grid the middle may lie beside the segment: the corners across must stay on their sides of both
  // halves.
  bool keepsSides(const Round &r, int he, const Point &mid) const
  {
    const auto across = [&](int h)
    {
      const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(h)];
      const Point &a = nodes_[static_cast<std::size_t>(e.origin)];
      const Point &b = nodes_[static_cast<std::size_t>(halfEdgeDest(r.dcel, h))];
      const Point &c = nodes_[static_cast<std::size_t>(halfEdgeDest(r.dcel, e.next))];
      return orient2d(a, mid, c) > 0 && orient2d(mid, b, c) > 0;
    };
    return across(he) && across(r.dcel.halfEdges[static_cast<std::size_t>(he)].twin);
  }

  bool onChart(int node) const
  {
    return static_cast<std::size_t>(node) < in_.base->nodes.size() || charted_[static_cast<std::size_t>(node)] >= 0;
  }

  // The size to which the cells grow from the shortest side of the wishing triangle on the way to the segment. No size
  // where that side only leads from one charted object to another, as two lines side by side have no cells between
  // them, nor where the cells are about as large as the place asks for.
  double cellAtSegment(const Round &r, int he, const Wish &w) const
  {
    int from = -1;
    int to = -1;
    double shortest = std::numeric_limits<double>::infinity();
    for (int side = 3 * w.face; side < 3 * w.face + 3; ++side)
    {
      const double length = distance(cornerOf(r, side), worldOf(halfEdgeDest(r.dcel, side)));
      if (length < shortest)
      {
        shortest = length;
        from = r.dcel.halfEdges[static_cast<std::size_t>(side)].origin;
        to = halfEdgeDest(r.dcel, side);
      }
    }
    if (from < 0 || (onChart(from) && onChart(to) && r.segments.count(std::minmax(from, to)) == 0))
    {
      return std::numeric_limits<double>::infinity();
    }
    const Vec2 a = worldOf(from);
    const Vec2 b = worldOf(to);
    const double cell = shortest + kGrading * distanceToSegment({0.5 * (a[0] + b[0]), 0.5 * (a[1] + b[1])},
                                                                cornerOf(r, he), worldOf(halfEdgeDest(r.dcel, he)));
    return kLongSegment * cell < w.cellM ? cell : std::numeric_limits<double>::infinity();
  }

  bool splitSegment(Round &r, int he, const Wish &w)
  {
    const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(he)];
    const int to = halfEdgeDest(r.dcel, he);
    const auto known = r.segments.find(std::minmax(e.origin, to));
    if (known == r.segments.end() ||
        distance(worldOf(e.origin), worldOf(to)) <= kLongSegment * cellAtSegment(r, he, w) || !isIsobath(r, e, to))
    {
      return false;
    }
    const int across = r.dcel.halfEdges[static_cast<std::size_t>(e.twin)].face;
    const Point &a = nodes_[static_cast<std::size_t>(e.origin)];
    const Point &b = nodes_[static_cast<std::size_t>(to)];
    const auto mid = segmentMiddle(a, b);
    if (!mid || r.claimed[static_cast<std::size_t>(e.face)] != 0 || r.claimed[static_cast<std::size_t>(across)] != 0 ||
        !keepsSides(r, he, *mid) || !add(*mid, baseFace_[static_cast<std::size_t>(e.origin)]))
    {
      return false;
    }
    const int added = static_cast<int>(nodes_.size()) - 1;
    charted_.back() = chartedOf(e.origin);
    for (const std::size_t i : known->second)
    {
      constraints_.push_back({added, constraints_[i].v, constraints_[i].wall});
      constraints_[i].v = added;
    }
    r.claimed[static_cast<std::size_t>(e.face)] = r.claimed[static_cast<std::size_t>(across)] = 1;
    return true;
  }

  bool insideGrid(const Vec2 &p) const
  {
    return p[0] >= q_.toWorldX(-kGridMax) && p[0] <= q_.toWorldX(kGridMax) && p[1] >= q_.toWorldY(-kGridMax) &&
           p[1] <= q_.toWorldY(kGridMax);
  }

  bool grant(Round &r, const Wish &w)
  {
    const Circle c = circumcircle(cornerOf(r, 3 * w.face), cornerOf(r, 3 * w.face + 1), cornerOf(r, 3 * w.face + 2));
    if (!std::isfinite(c.radius) || !insideGrid(c.centre))
    {
      return false;
    }
    const Point p = q_.toGrid(c.centre[0], c.centre[1]);
    const Site site = siteOf(r, w, p, c.centre);
    if (site.barrier >= 0)
    {
      return splitSegment(r, site.barrier, w);
    }
    const Triangle &t = r.ct.mesh.triangles[static_cast<std::size_t>(w.face)];
    if (site.cavity.empty() || !add(p, baseFace_[static_cast<std::size_t>(std::max({t.a, t.b, t.c}))]))
    {
      return false;
    }
    for (const int f : site.cavity)
    {
      r.claimed[static_cast<std::size_t>(f)] = 1;
    }
    return true;
  }

  bool refineOnce()
  {
    Round r;
    r.ct = delaunayConstrained(nodes_, constraints_);
    for (std::size_t i = 0; i < constraints_.size(); ++i)
    {
      r.segments[std::minmax(constraints_[i].u, constraints_[i].v)].push_back(i);
    }
    r.dcel = buildDcel(r.ct);
    const std::size_t faces = r.ct.mesh.triangles.size();
    r.claimed.assign(faces, 0);
    r.stamp.assign(faces, -1);
    std::vector<Wish> wishes;
    for (std::size_t f = 0; f < faces; ++f)
    {
      if (const std::optional<Wish> w = wishOf(r, static_cast<int>(f)))
      {
        wishes.push_back(*w);
      }
    }
    std::sort(wishes.begin(), wishes.end(), [](const Wish &a, const Wish &b)
              { return a.weight != b.weight ? a.weight > b.weight : placeOf(a.at) < placeOf(b.at); });
    std::size_t added = 0;
    for (const Wish &w : wishes)
    {
      added += !full() && r.claimed[static_cast<std::size_t>(w.face)] == 0 && grant(r, w) ? 1 : 0;
    }
    LL_LOG("MESH", "round wishes=%zu added=%zu", wishes.size(), added);
    return added * kWorthwhile > nodes_.size();
  }

  const GradedMeshInput &in_;
  const Quantizer &q_;
  Dcel baseDcel_;
  std::vector<Point> nodes_;
  std::vector<int> baseFace_;
  std::vector<double> cellM_; // the cell wanted at each node
  std::vector<ConstraintSegment> constraints_;
  std::vector<int> charted_; // for a vertex on a charted line a charted node of the line, else -1
  std::set<std::pair<std::int64_t, std::int64_t>> taken_;
  std::vector<FineSpot> fine_;
};

} // namespace

GradedMesh gradedMesh(const GradedMeshInput &in)
{
  return in.baseTin->ct.mesh.triangles.empty() ? GradedMesh{{}, {}, in.base->constraints} : GradedMesher(in).run();
}

namespace
{

constexpr double kCellsPerGap = 3.0;
constexpr double kFinestByForm = 3.0; // the cell of a form by the finest cell at an end
constexpr double kNeedle = 1.0 / 3.0; // a gap by the cell beside it: from here on the triangles across are needles

double metresToSide(const CdtInput &in, const Quantizer &q, const ConstraintSegment &c, const Point &p)
{
  const auto from = [&](int node)
  {
    const Point &n = in.nodes[static_cast<std::size_t>(node)];
    return std::array<double, 2>{q.toWorldX(n.x) - q.toWorldX(p.x), q.toWorldY(n.y) - q.toWorldY(p.y)};
  };
  const auto a = from(c.u);
  const auto b = from(c.v);
  const double dx = b[0] - a[0];
  const double dy = b[1] - a[1];
  const double len2 = dx * dx + dy * dy;
  const double t = len2 > 0.0 ? std::clamp(-(a[0] * dx + a[1] * dy) / len2, 0.0, 1.0) : 0.0;
  return std::hypot(a[0] + t * dx, a[1] + t * dy);
}

double gapBeside(const CdtInput &held, const Quantizer &q, std::size_t node)
{
  double best = std::numeric_limits<double>::infinity();
  for (const ConstraintSegment &c : held.constraints)
  {
    if (held.depth[static_cast<std::size_t>(c.u)] != held.depth[node])
    {
      best = std::min(best, metresToSide(held, q, c, held.nodes[node]));
    }
  }
  return best;
}

// The nodes on the outline of the triangulation, where lines end because the chart does.
std::vector<char> rimNodes(const Triangulation &mesh)
{
  std::map<std::pair<int, int>, int> faces;
  for (const Triangle &t : mesh.triangles)
  {
    for (const auto &[u, v] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      ++faces[std::minmax(u, v)];
    }
  }
  std::vector<char> out(mesh.vertices.size(), 0);
  for (const auto &[ends, count] : faces)
  {
    if (count == 1)
    {
      out[static_cast<std::size_t>(ends.first)] = 1;
      out[static_cast<std::size_t>(ends.second)] = 1;
    }
  }
  return out;
}

std::vector<int> sidesAtNodes(const CdtInput &in)
{
  std::vector<int> out(in.nodes.size(), 0);
  for (const ConstraintSegment &c : in.constraints)
  {
    ++out[static_cast<std::size_t>(c.u)];
    ++out[static_cast<std::size_t>(c.v)];
  }
  return out;
}

} // namespace

std::vector<FinePlace> placesOfLineEnds(const CdtInput &held, const Triangulation &mesh, const Quantizer &q,
                                        const std::vector<double> &formCellM)
{
  std::vector<FinePlace> out;
  const std::vector<int> sides = sidesAtNodes(held);
  const std::vector<char> rim = rimNodes(mesh);
  for (std::size_t i = 0; i < std::min(held.nodes.size(), formCellM.size()); ++i)
  {
    if (sides[i] != 1 || rim[i] != 0 || held.wallNode[i] || !(held.depth[i] > 0.0))
    {
      continue;
    }
    const double finest = formCellM[i] / kFinestByForm;
    const double gap = gapBeside(held, q, i);
    if (std::isfinite(gap) && gap > finest)
    {
      out.push_back({held.nodes[i], std::max(gap / kCellsPerGap, finest)});
    }
  }
  return out;
}

std::vector<FinePlace> placesOfTightGaps(const CdtInput &held, const Quantizer &q, const std::vector<double> &formCellM,
                                         const std::vector<double> &cellM)
{
  std::vector<FinePlace> out;
  const std::vector<int> sides = sidesAtNodes(held);
  for (std::size_t i = 0; i < std::min(held.nodes.size(), formCellM.size()); ++i)
  {
    if (sides[i] != 0 || held.wallNode[i] || !(held.depth[i] > 0.0))
    {
      continue;
    }
    const double gap = gapBeside(held, q, i);
    if (gap < kNeedle * cellM[i] && gap > 0.0)
    {
      out.push_back({held.nodes[i], std::max(gap, formCellM[i] / kFinestByForm)});
    }
  }
  return out;
}

} // namespace leadline
