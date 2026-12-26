#include "interpolate/graded_mesh.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <set>
#include <utility>

#include "dcel_ops.h"
#include "geomorph/segment_index.h"
#include "interpolate/chart_object_mesh.h"
#include "interpolate/sample.h"
#include "interpolate/strip_common.h"
#include "log.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;

constexpr double kGrading = 0.45;            // growth of the cell per metre of distance from a sounding
constexpr double kWideCells = 4.0;           // cells across the local spacing of the soundings, far from any
constexpr double kRingReach = 0.5;           // share of the gap that the rings fill
constexpr double kEquilateral = 0.866;       // height of an equilateral triangle by its side
constexpr double kMaxRadius = 0.75;          // circumradius by cell size; 0.577 is equilateral
constexpr double kMaxRadiusEdge = 1.4142136; // circumradius by shortest edge: no angle under 20.7 degrees
constexpr double kSegmentClearance = 0.35;   // of the cell or the segment, whichever is shorter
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

struct RingedSounding
{
  Vec2 at{};
  double gapM = 0.0;
  double cellM = 0.0;
  int node = -1;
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
};

class GradedMesher
{
public:
  explicit GradedMesher(const GradedMeshInput &in)
      : in_(in), q_(*in.quant), baseDcel_(buildDcel(in.baseTin->ct)), nodes_(in.base->nodes),
        baseFace_(in.base->nodes.size(), -1), taken_(strip_detail::nodeKeySet(in.base->nodes))
  {
    for (std::size_t f = 0; f < in.baseTin->ct.mesh.triangles.size(); ++f)
    {
      const Triangle &t = in.baseTin->ct.mesh.triangles[f];
      for (const int v : {t.a, t.b, t.c})
      {
        baseFace_[static_cast<std::size_t>(v)] = static_cast<int>(f);
      }
    }
    findSoundings();
    for (std::size_t i = 0; i < nodes_.size(); ++i)
    {
      cellM_.push_back(cellAt(nodes_[i], baseFace_[i]));
    }
  }

  std::vector<GradedVertex> run()
  {
    for (const RingedSounding &s : soundings_)
    {
      addRings(s);
    }
    const std::size_t ringed = nodes_.size() - in_.base->nodes.size();
    int rounds = 0;
    while (rounds < kMaxRounds && refineOnce())
    {
      ++rounds;
    }
    std::vector<GradedVertex> out;
    for (std::size_t i = in_.base->nodes.size(); i < nodes_.size(); ++i)
    {
      out.push_back({nodes_[i], baseFace_[i]});
    }
    LL_LOG("MESH", "soundings=%zu ring_vertices=%zu refined=%zu rounds=%d", soundings_.size(), ringed,
           out.size() - ringed, rounds);
    return out;
  }

private:
  Vec2 world(const Point &p) const { return {q_.toWorldX(p.x), q_.toWorldY(p.y)}; }
  Vec2 worldOf(int node) const { return world(nodes_[static_cast<std::size_t>(node)]); }
  bool full() const
  {
    return in_.maxVertices > 0 && nodes_.size() >= in_.base->nodes.size() + static_cast<std::size_t>(in_.maxVertices);
  }

  void findSoundings()
  {
    SegmentIndex lines;
    std::vector<std::pair<Vec2, Vec2>> segs;
    for (const ConstraintSegment &c : in_.base->constraints)
    {
      segs.emplace_back(worldOf(c.u), worldOf(c.v));
    }
    lines.build(segs);
    std::vector<double> gap(nodes_.size(), std::numeric_limits<double>::infinity());
    std::vector<char> wet(nodes_.size(), 0);
    measureNeighbours(gap, wet);
    for (std::size_t i = 0; i < nodes_.size(); ++i)
    {
      if (in_.spacing->isSounding[i] == 0 || wet[i] == 0)
      {
        continue;
      }
      const Vec2 at = worldOf(static_cast<int>(i));
      Vec2 foot{};
      const double toLine = !lines.empty() && lines.nearest(at, foot) ? distance(at, foot) : gap[i];
      const double g = std::min(gap[i], toLine);
      if (std::isfinite(g) && g > 0.0)
      {
        soundings_.push_back({at, g, g / std::max(1.0, in_.cellsPerGap), static_cast<int>(i)});
      }
    }
    std::sort(soundings_.begin(), soundings_.end(), [](const RingedSounding &a, const RingedSounding &b)
              { return a.at != b.at ? a.at < b.at : a.node < b.node; });
  }

  void measureNeighbours(std::vector<double> &gap, std::vector<char> &wet) const
  {
    for (std::size_t f = 0; f < in_.baseTin->ct.mesh.triangles.size(); ++f)
    {
      const Triangle &t = in_.baseTin->ct.mesh.triangles[f];
      for (const auto &[u, v] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
      {
        const auto a = static_cast<std::size_t>(u);
        const auto b = static_cast<std::size_t>(v);
        const double len = distance(worldOf(u), worldOf(v));
        gap[a] = std::min(gap[a], len);
        gap[b] = std::min(gap[b], len);
        wet[a] = !(*in_.land)[f] ? 1 : wet[a];
        wet[b] = !(*in_.land)[f] ? 1 : wet[b];
      }
    }
  }

  // The cell that the soundings allow at a place; `best` is the size without them.
  double ringCell(const Vec2 &p, double best) const
  {
    const auto from = std::lower_bound(soundings_.begin(), soundings_.end(), p[0],
                                       [](const RingedSounding &s, double x) { return s.at[0] < x; });
    const auto offer = [&best, &p](const RingedSounding &s)
    { best = std::min(best, std::max(s.cellM, kGrading * distance(s.at, p))); };
    for (auto it = from; it != soundings_.end() && kGrading * (it->at[0] - p[0]) < best; ++it)
    {
      offer(*it);
    }
    for (auto it = from; it != soundings_.begin() && kGrading * (p[0] - std::prev(it)->at[0]) < best; --it)
    {
      offer(*std::prev(it));
    }
    return best;
  }

  double cellAt(const Point &p, int baseFace) const
  {
    if (baseFace < 0) // a node of no triangle
    {
      return in_.spacing->soundingFallbackM;
    }
    const Triangle &t = in_.baseTin->ct.mesh.triangles[static_cast<std::size_t>(baseFace)];
    const std::vector<Point> &v = in_.baseTin->ct.mesh.vertices;
    const std::vector<double> &s = in_.spacing->wideSpacingM;
    const auto a = static_cast<std::size_t>(t.a);
    const auto b = static_cast<std::size_t>(t.b);
    const auto c = static_cast<std::size_t>(t.c);
    const double spacing = baryDepth(P1Triangle{v[a], v[b], v[c], s[a], s[b], s[c]}, p);
    return ringCell(world(p), std::max(1e-3, spacing / kWideCells));
  }

  bool add(const Point &p, int hint)
  {
    const int face = locateFace(baseDcel_, p, hint);
    if (face < 0 || (*in_.land)[static_cast<std::size_t>(face)] || !taken_.insert({p.x, p.y}).second)
    {
      return false;
    }
    nodes_.push_back(p);
    baseFace_.push_back(face);
    cellM_.push_back(cellAt(p, face));
    return true;
  }

  // The disc of half the gap holds no charted object and no ring of another sounding.
  void addRings(const RingedSounding &s)
  {
    double turn = 0.0;
    for (double r = s.cellM; r <= kRingReach * s.gapM;)
    {
      const double cell = std::max(s.cellM, kGrading * r);
      const int count = std::max(6, static_cast<int>(std::lround(2.0 * M_PI * r / cell)));
      for (int k = 0; k < count && !full(); ++k)
      {
        const double angle = 2.0 * M_PI * (k + turn) / count;
        add(q_.toGrid(s.at[0] + r * std::cos(angle), s.at[1] + r * std::sin(angle)),
            baseFace_[static_cast<std::size_t>(s.node)]);
      }
      turn = 0.5 - turn;
      r += kEquilateral * cell;
    }
  }

  struct Round
  {
    ConstrainedTriangulation ct;
    Dcel dcel;
    std::vector<char> claimed;
    std::vector<int> stamp; // the face was looked at for this wish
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
    return weight > 1.0 ? std::optional<Wish>({f, weight, cell}) : std::nullopt;
  }

  // Walk from the wishing triangle to its circumcentre; -1 where a charted line or the rim is in the way.
  int walkTo(const Round &r, int face, const Point &p) const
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
  std::vector<int> cavityOf(Round &r, int face, const Vec2 &p, const Wish &w) const
  {
    std::vector<int> cavity{face};
    r.stamp[static_cast<std::size_t>(face)] = w.face;
    for (std::size_t i = 0; i < cavity.size(); ++i)
    {
      const int f = cavity[i];
      for (int he = 3 * f; he < 3 * f + 3; ++he)
      {
        const HalfEdge &e = r.dcel.halfEdges[static_cast<std::size_t>(he)];
        if (r.claimed[static_cast<std::size_t>(f)] != 0 || (isBarrier(e) && crowds(r, he, p, w.cellM)))
        {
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

  bool grant(Round &r, const Wish &w)
  {
    const Circle c = circumcircle(cornerOf(r, 3 * w.face), cornerOf(r, 3 * w.face + 1), cornerOf(r, 3 * w.face + 2));
    if (!std::isfinite(c.radius))
    {
      return false;
    }
    const Point p = q_.toGrid(c.centre[0], c.centre[1]);
    const int face = walkTo(r, w.face, p);
    const std::vector<int> cavity = face < 0 ? std::vector<int>{} : cavityOf(r, face, c.centre, w);
    const Triangle &t = r.ct.mesh.triangles[static_cast<std::size_t>(w.face)];
    if (cavity.empty() || !add(p, baseFace_[static_cast<std::size_t>(std::max({t.a, t.b, t.c}))]))
    {
      return false;
    }
    for (const int f : cavity)
    {
      r.claimed[static_cast<std::size_t>(f)] = 1;
    }
    return true;
  }

  bool refineOnce()
  {
    Round r;
    r.ct = delaunayConstrained(nodes_, in_.base->constraints);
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
              { return a.weight != b.weight ? a.weight > b.weight : a.face < b.face; });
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
  std::set<std::pair<std::int64_t, std::int64_t>> taken_;
  std::vector<RingedSounding> soundings_;
};

} // namespace

std::vector<GradedVertex> gradedMeshVertices(const GradedMeshInput &in)
{
  return in.baseTin->ct.mesh.triangles.empty() ? std::vector<GradedVertex>{} : GradedMesher(in).run();
}

} // namespace leadline
