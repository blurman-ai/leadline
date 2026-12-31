#include "interpolate/curved_tin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <numeric>
#include <unordered_map>
#include <utility>
#include <vector>

#include "dcel.h"
#include "interpolate/clough_tocher.h"
#include "interpolate/face_data.h"
#include "interpolate/level_line_slope.h"
#include "log.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Slope = std::array<double, 2>;
using Corners = std::array<int, 3>;

constexpr double kInf = std::numeric_limits<double>::infinity();
constexpr double kDepthEpsM = 1e-9;
constexpr double kFlatM = 1e-6;         // a rise too small to make a top or a bottom
constexpr double kHalfDecimetre = 0.05; // a sounding is charted to 0.1 m

std::size_t at(int i) { return static_cast<std::size_t>(i); }

Corners cornersOf(const Triangle &t) { return {t.a, t.b, t.c}; }

Slope along(const std::vector<Point> &pts, int from, int to)
{
  return {static_cast<double>(pts[at(to)].x - pts[at(from)].x), static_cast<double>(pts[at(to)].y - pts[at(from)].y)};
}

double cross(const Slope &a, const Slope &b) { return a[0] * b[1] - a[1] * b[0]; }
double dot(const Slope &a, const Slope &b) { return a[0] * b[0] + a[1] * b[1]; }

// The slope that rises by `ra` along `a` and by `rb` along `b`.
Slope slopeFrom(const Slope &a, double ra, const Slope &b, double rb)
{
  const double d = cross(a, b);
  return d == 0.0 ? Slope{0.0, 0.0} : Slope{(ra * b[1] - rb * a[1]) / d, (rb * a[0] - ra * b[0]) / d};
}

struct Curving
{
  const TinField *tin = nullptr;
  const std::vector<bool> *land = nullptr;
  const std::vector<double> *levels = nullptr;
};

struct Bounds
{
  double least = -kInf;
  double most = kInf;
};

// The patches of one TIN. Every corner of a face belongs to a sector: the corners at one vertex that a line of the
// chart does not part. A sector has one slope and one factor that makes it gentler.
class Patches
{
public:
  explicit Patches(const Curving &in)
      : in_(in), tin_(*in.tin), faces_(tin_.ct.mesh.triangles), pts_(tin_.ct.mesh.vertices), dcel_(buildDcel(tin_.ct)),
        hard_(dcel_.halfEdges.size(), 1), bounds_(faces_.size()), changed_(faces_.size())
  {
    std::iota(changed_.begin(), changed_.end(), 0);
    markFlatFaces();
    markHardEdges();
    findSectors();
    meanSlopes();
    findStrips(); // a charted line parts these, so before its sides are joined
    joinAcrossLines();
  }

  [[nodiscard]] bool flat(int face) const { return flat_[at(face)] != 0; }
  [[nodiscard]] bool hard(int halfEdge) const { return hard_[at(halfEdge)] != 0; }
  [[nodiscard]] const std::vector<Slope> &slopes() const { return corner_; }

  // Slopes gentler until every patch is within its bounds. All faces are looked at before any slope changes, so the
  // order of the faces does not matter.
  void limit(CurvingStats &stats)
  {
    constexpr int kRounds = 60;
    std::vector<int> open = std::exchange(changed_, {});
    for (int round = 0; round <= kRounds && !open.empty(); ++round)
    {
      open = limitOnce(open, round == kRounds);
    }
    stats.unlimited = static_cast<int>(open.size());
    stats.limitedSlopes =
        static_cast<int>(std::count_if(factor_.begin(), factor_.end(), [](double s) { return s < 1.0; }));
    settle();
  }

  // One step gentler: first the patch may not leave the range of its own corners, then its corners get no slope, then
  // it is the plain triangle, and the faces beside it keep straight edges to it. False if it was that already.
  bool tighten(int face)
  {
    if (flat(face))
    {
      return false;
    }
    const Bounds own = rangeOf(faces_[at(face)]);
    const auto corner = sector_.begin() + 3 * face;
    if (bounds_[at(face)].least != own.least || bounds_[at(face)].most != own.most)
    {
      bounds_[at(face)] = own;
    }
    else if (std::any_of(corner, corner + 3, [this](int s) { return factor_[at(s)] > 0.0; }))
    {
      std::for_each(corner, corner + 3, [this](int s) { factor_[at(s)] = 0.0; });
    }
    else
    {
      flatten(face);
    }
    changed_.push_back(face);
    return true;
  }

private:
  // Land, and needles on the rim: between two far points of the rim a triangle has nothing to bend over, and the edge
  // that nothing continues would lie along the isobaths.
  void markFlatFaces()
  {
    constexpr double kNeedle = 0.1; // height to length
    flat_.assign(faces_.size(), 0);
    for (std::size_t f = 0; f < faces_.size(); ++f)
    {
      const Corners v = cornersOf(faces_[f]);
      flat_[f] = !in_.land->empty() && (*in_.land)[f] ? 1 : 0;
      for (std::size_t k = 0; k < 3; ++k)
      {
        const Slope e = along(pts_, v[k], v[(k + 1) % 3]);
        const double area = std::abs(cross(e, along(pts_, v[k], v[(k + 2) % 3])));
        flat_[f] |= dcel_.halfEdges[3 * f + k].twin < 0 && area < kNeedle * dot(e, e) ? 1 : 0;
      }
    }
  }

  void flatten(int face)
  {
    flat_[at(face)] = 1;
    for (std::size_t h = 3 * at(face); h < 3 * at(face) + 3; ++h)
    {
      hard_[h] = 1;
      if (const int twin = dcel_.halfEdges[h].twin; twin >= 0)
      {
        hard_[at(twin)] = 1;
        changed_.push_back(dcel_.halfEdges[at(twin)].face);
      }
    }
  }

  void markHardEdges()
  {
    for (std::size_t h = 0; h < hard_.size(); ++h)
    {
      const HalfEdge &e = dcel_.halfEdges[h];
      if (e.twin >= 0 && !e.constrained && !e.wall)
      {
        hard_[h] = flat(e.face) != flat(dcel_.halfEdges[at(e.twin)].face) ? 1 : 0;
      }
    }
  }

  static int root(std::vector<int> &up, int x)
  {
    while (up[at(x)] != x)
    {
      up[at(x)] = up[at(up[at(x)])];
      x = up[at(x)];
    }
    return x;
  }

  // Half-edge h starts at corner h; its twin ends there, so the corner after the twin is the same vertex.
  void findSectors()
  {
    std::vector<int> up(3 * faces_.size());
    std::iota(up.begin(), up.end(), 0);
    for (int h = 0; h < static_cast<int>(up.size()); ++h)
    {
      if (!hard(h))
      {
        const int a = root(up, h);
        const int b = root(up, dcel_.halfEdges[at(dcel_.halfEdges[at(h)].twin)].next);
        up[at(std::max(a, b))] = std::min(a, b);
      }
    }
    std::vector<int> number(up.size(), -1);
    int count = 0;
    sector_.resize(up.size());
    for (int c = 0; c < static_cast<int>(up.size()); ++c)
    {
      int &n = number[at(root(up, c))];
      n = n < 0 ? count++ : n;
      sector_[at(c)] = n;
    }
    slope_.assign(at(count), Slope{0.0, 0.0});
    factor_.assign(at(count), 1.0);
  }

  [[nodiscard]] double rise(int from, int to) const { return tin_.depth[at(to)] - tin_.depth[at(from)]; }

  struct Fan
  {
    double weight = 0.0;
    bool shallower = false; // a neighbour is
    bool deeper = false;
    bool parted = false; // by a hard edge, so that it is not the whole of the bottom around
  };

  // Max (1999): facets weighted by sin / (l1 l2), exact on a sphere.
  void addFacet(std::size_t f, std::size_t k, std::vector<Fan> &fans)
  {
    const Corners v = cornersOf(faces_[f]);
    const std::size_t s = at(sector_[3 * f + k]);
    const int b = v[(k + 1) % 3];
    const int c = v[(k + 2) % 3];
    const Slope eb = along(pts_, v[k], b);
    const Slope ec = along(pts_, v[k], c);
    const double w = std::abs(cross(eb, ec)) / (dot(eb, eb) * dot(ec, ec));
    const Slope facet = slopeFrom(eb, rise(v[k], b), ec, rise(v[k], c));
    slope_[s] = {slope_[s][0] + w * facet[0], slope_[s][1] + w * facet[1]};
    Fan &fan = fans[s];
    fan.weight += w;
    fan.shallower = fan.shallower || rise(v[k], b) < 0.0 || rise(v[k], c) < 0.0;
    fan.deeper = fan.deeper || rise(v[k], b) > 0.0 || rise(v[k], c) > 0.0;
    fan.parted = fan.parted || hard_[3 * f + k] != 0 || hard_[3 * f + (k + 2) % 3] != 0;
  }

  void meanSlopes()
  {
    std::vector<Fan> fans(slope_.size());
    for (std::size_t c = 0; c < sector_.size(); ++c)
    {
      addFacet(c / 3, c % 3, fans);
    }
    for (std::size_t s = 0; s < slope_.size(); ++s)
    {
      const bool top = !fans[s].parted && (!fans[s].shallower || !fans[s].deeper);
      const double w = top || fans[s].weight == 0.0 ? 0.0 : 1.0 / fans[s].weight;
      slope_[s] = {slope_[s][0] * w, slope_[s][1] * w};
    }
  }

  [[nodiscard]] Bounds rangeOf(const Triangle &t) const
  {
    const auto [least, most] = std::minmax({tin_.depth[at(t.a)], tin_.depth[at(t.b)], tin_.depth[at(t.c)]});
    return {least, most};
  }

  // By vertex: how many ways out along charted level lines.
  [[nodiscard]] std::vector<int> levelWays() const
  {
    std::vector<int> out(pts_.size(), 0);
    for (const ConstraintSegment &c : tin_.ct.constrained)
    {
      const int one = !c.wall && rise(c.u, c.v) == 0.0 ? 1 : 0;
      out[at(c.u)] += one;
      out[at(c.v)] += one;
    }
    return out;
  }

  // #317: where a charted line ends nothing parts the bottom around it, but a face at the end that lies on one side of
  // its level stays there.
  [[nodiscard]] Bounds beyondLineEnds(const Triangle &t, const std::vector<int> &ways) const
  {
    const Bounds own = rangeOf(t);
    Bounds out;
    for (const int v : cornersOf(t))
    {
      const double level = tin_.depth[at(v)];
      if (ways[at(v)] == 1)
      {
        out.least = own.least == level ? level : out.least;
        out.most = own.most == level ? level : out.most;
      }
    }
    return out;
  }

  // The charted levels around the face. A level bounds it only if all the bottom around its corners, as far as the
  // charted lines, is on one side: a vertex may lie on a level that the chart does not draw there. Shallower than the
  // first level there is nothing but that bottom itself; deeper than the last the chart sets no bound.
  void findStrips()
  {
    std::vector<Bounds> around(slope_.size(), Bounds{kInf, -kInf});
    const auto widen = [](Bounds &b, const Bounds &by)
    {
      b.least = std::min(b.least, by.least);
      b.most = std::max(b.most, by.most);
    };
    for (std::size_t c = 0; c < sector_.size(); ++c)
    {
      widen(around[at(sector_[c])], rangeOf(faces_[c / 3]));
    }
    const std::vector<double> &l = *in_.levels;
    const std::vector<int> ways = levelWays();
    for (std::size_t f = 0; f < faces_.size(); ++f)
    {
      Bounds own = rangeOf(faces_[f]);
      for (std::size_t k = 0; k < 3; ++k)
      {
        widen(own, around[at(sector_[3 * f + k])]);
      }
      const auto above = std::upper_bound(l.begin(), l.end(), own.least);
      const auto below = std::lower_bound(l.begin(), l.end(), own.most);
      const Bounds end = beyondLineEnds(faces_[f], ways);
      bounds_[f] = {std::max(end.least, above == l.begin() ? own.least : *(above - 1)),
                    std::min(end.most, below == l.end() ? kInf : *below)};
    }
  }

  void joinAcrossLines()
  {
    const std::vector<int> same = joinSlopesAcrossLevelLines({&tin_, &dcel_, &flat_, &hard_, &sector_}, slope_);
    std::transform(sector_.begin(), sector_.end(), sector_.begin(), [&same](int s) { return same[at(s)]; });
  }

  // Slopes at the corners of a face with every sector slope times its factor times `share`. Along a hard edge the
  // surface follows the edge, whatever the slope beside it: a level line with a corner has no single slope there.
  [[nodiscard]] std::array<Slope, 3> cornerSlopes(int face, double share) const
  {
    const Corners v = cornersOf(faces_[at(face)]);
    std::array<Slope, 3> out{};
    if (flat(face))
    {
      const Slope flat =
          slopeFrom(along(pts_, v[0], v[1]), rise(v[0], v[1]), along(pts_, v[0], v[2]), rise(v[0], v[2]));
      return {flat, flat, flat};
    }
    for (std::size_t k = 0; k < 3; ++k)
    {
      const std::size_t c = 3 * at(face) + k;
      const std::size_t before = 3 * at(face) + (k + 2) % 3;
      const std::size_t s = at(sector_[c]);
      const Slope g = {slope_[s][0] * factor_[s] * share, slope_[s][1] * factor_[s] * share};
      if (hard_[c] == 0 && hard_[before] == 0)
      {
        out[k] = g;
        continue;
      }
      const int b = v[(k + 1) % 3];
      const int d = v[(k + 2) % 3];
      const Slope eb = along(pts_, v[k], b);
      const Slope ed = along(pts_, v[k], d);
      out[k] = slopeFrom(eb, hard_[c] != 0 ? rise(v[k], b) : dot(g, eb), ed,
                         hard_[before] != 0 ? rise(v[k], d) : dot(g, ed));
    }
    return out;
  }

  [[nodiscard]] std::array<CloughTocherMicro, 3> microsOf(int face, double share) const
  {
    const Corners v = cornersOf(faces_[at(face)]);
    std::array<V2, 3> u{};
    std::array<double, 3> z{};
    for (std::size_t k = 0; k < 3; ++k)
    {
      u[k] = {static_cast<double>(pts_[at(v[k])].x), static_cast<double>(pts_[at(v[k])].y)};
      z[k] = tin_.depth[at(v[k])];
    }
    return cloughTocherMicros(u, z, cornerSlopes(face, share));
  }

  // The largest share of its slopes with which the patch is in bounds: its ordinates are linear in the share, and the
  // patch lies within their range.
  [[nodiscard]] double shareWithin(int face) const
  {
    const Bounds &b = bounds_[at(face)];
    const auto full = microsOf(face, 1.0);
    const auto none = microsOf(face, 0.0);
    double share = 1.0;
    for (std::size_t m = 0; m < 3; ++m)
    {
      for (std::size_t i = 0; i < 10; ++i)
      {
        const double z = full[m].ord[i];
        const double z0 = none[m].ord[i];
        if (z > b.most + kDepthEpsM || z < b.least - kDepthEpsM)
        {
          const double room = (z > b.most ? b.most : b.least) - z0;
          share = std::min(share, z == z0 ? 0.0 : std::clamp(room / (z - z0), 0.0, 1.0));
        }
      }
    }
    return share;
  }

  // For every sector the least share that a face at it asks for.
  [[nodiscard]] std::vector<double> sharesOf(const std::vector<int> &open, bool last) const
  {
    std::vector<double> share(factor_.size(), 1.0);
    for (const int f : open)
    {
      const double s = flat(f) ? 1.0 : shareWithin(f);
      for (std::size_t k = 0; s < 1.0 && k < 3; ++k)
      {
        double &mine = share[at(sector_[3 * at(f) + k])];
        mine = std::min(mine, last ? 0.0 : s);
      }
    }
    return share;
  }

  // Returns the faces that are out of bounds with the new slopes.
  std::vector<int> limitOnce(const std::vector<int> &open, bool last)
  {
    const std::vector<double> share = sharesOf(open, last);
    std::transform(factor_.begin(), factor_.end(), share.begin(), factor_.begin(), std::multiplies<>());
    std::vector<int> next;
    for (int f = 0; f < static_cast<int>(faces_.size()); ++f)
    {
      const auto corner = sector_.begin() + 3 * f;
      const bool touched = std::any_of(corner, corner + 3, [&](int s) { return share[at(s)] < 1.0; });
      if (touched && !flat(f) && shareWithin(f) < 1.0 - 1e-6)
      {
        next.push_back(f);
      }
    }
    return next;
  }

  void settle()
  {
    corner_.assign(3 * faces_.size(), Slope{0.0, 0.0});
    for (int f = 0; f < static_cast<int>(faces_.size()); ++f)
    {
      const std::array<Slope, 3> g = cornerSlopes(f, 1.0);
      std::copy(g.begin(), g.end(), corner_.begin() + 3 * f);
    }
  }

  Curving in_;
  const TinField &tin_;
  const std::vector<Triangle> &faces_;
  const std::vector<Point> &pts_;
  Dcel dcel_;
  std::vector<char> flat_;     // by face
  std::vector<char> hard_;     // by half-edge: the surface may break there, and the edge is not cut
  std::vector<int> sector_;    // by corner
  std::vector<Slope> slope_;   // by sector
  std::vector<double> factor_; // by sector
  std::vector<Bounds> bounds_; // by face
  std::vector<Slope> corner_;  // by corner, settled
  std::vector<int> changed_;   // faces with new bounds
};

using EdgeKey = std::uint64_t;

EdgeKey keyOf(int a, int b)
{
  const auto [low, high] = std::minmax(a, b);
  return (static_cast<EdgeKey>(low) << 32U) | static_cast<EdgeKey>(high);
}

std::array<int, 2> endsOf(EdgeKey e) { return {static_cast<int>(e >> 32U), static_cast<int>(e & 0xffffffffU)}; }

using Middles = std::unordered_map<EdgeKey, int>;

// Cuts faces at the middles of their edges, so that neighbours always fit.
class Cutter
{
public:
  Cutter(const TinField &tin, const DrawParams &params) : in_(tin), params_(params)
  {
    out_.tin.ct = tin.ct;
    out_.tin.depth = tin.depth;
    out_.tin.limited = tin.limited;
    out_.tin.quayFeet = tin.quayFeet;
    out_.tin.quayPanels = tin.quayPanels;
    out_.fromFace.resize(tin.ct.mesh.triangles.size());
    fresh_.assign(out_.fromFace.size(), 1);
    std::iota(out_.fromFace.begin(), out_.fromFace.end(), 0);
    patch_.reserve(out_.fromFace.size());
    for (int f = 0; f < static_cast<int>(out_.fromFace.size()); ++f)
    {
      patch_.push_back(cloughTocherFaceMicros(tin, tin.slope, f));
    }
    for (const ConstraintSegment &c : tin.ct.constrained)
    {
      whole_.push_back(keyOf(c.u, c.v));
    }
    keepRims();
    std::sort(whole_.begin(), whole_.end());
  }

  DrawnTin run()
  {
    for (int i = 0; i < params_.maxCuts && cutOnce(); ++i)
    {
    }
    return std::move(out_);
  }

private:
  // Isobaths end on the rim of the chart and on the faces that are not drawn. A middle is rounded to the grid, so a cut
  // would leave their ends beside the edge.
  void keepRims()
  {
    const Dcel dcel = buildDcel(in_.ct);
    const auto drawn = [this](int f)
    { return params_.undrawn == nullptr || params_.undrawn->empty() || !(*params_.undrawn)[at(f)]; };
    for (const HalfEdge &e : dcel.halfEdges)
    {
      if (e.twin < 0 || drawn(e.face) != drawn(dcel.halfEdges[at(e.twin)].face))
      {
        whole_.push_back(keyOf(e.origin, dcel.halfEdges[at(e.next)].origin));
      }
    }
  }

  // An isobath in the flat triangle runs square to its slope, and in the patch square to the slope of the patch.
  [[nodiscard]] bool turns(int face) const
  {
    const Corners v = cornersOf(faces()[at(face)]);
    const Slope eb = along(pts(), v[0], v[1]);
    const Slope ec = along(pts(), v[0], v[2]);
    const std::vector<double> &z = out_.tin.depth;
    const std::array<CloughTocherMicro, 3> &patch = patch_[at(out_.fromFace[at(face)])];
    const Slope flat = slopeFrom(eb, z[at(v[1])] - z[at(v[0])], ec, z[at(v[2])] - z[at(v[0])]);
    const double reach = std::sqrt(std::max(dot(eb, eb), dot(ec, ec)));
    const double limit = std::sin(params_.turnDeg * M_PI / 180.0);
    return std::any_of(v.begin(), v.end(),
                       [&](int c)
                       {
                         const Slope g = cloughTocherMicrosGradAt(patch, pts()[at(c)]);
                         const double off = std::hypot(g[0] - flat[0], g[1] - flat[1]);
                         const double steep = std::max(std::hypot(g[0], g[1]), std::hypot(flat[0], flat[1]));
                         return steep * reach > kHalfDecimetre && off > limit * steep;
                       });
  }

  [[nodiscard]] bool mayCut(EdgeKey e) const
  {
    constexpr std::int64_t kShortest = 16; // grid steps: below that the rounding of the middle would tell
    const auto [i, j] = endsOf(e);
    const Point a = pts()[at(i)];
    const Point b = pts()[at(j)];
    return std::max(std::abs(a.x - b.x), std::abs(a.y - b.y)) >= kShortest &&
           !std::binary_search(whole_.begin(), whole_.end(), e);
  }

  [[nodiscard]] Middles edgesToCut() const
  {
    Middles out;
    for (int f = 0; f < static_cast<int>(faces().size()); ++f)
    {
      const Corners v = cornersOf(faces()[at(f)]);
      const bool cut = fresh_[at(f)] != 0 && turns(f);
      for (std::size_t k = 0; cut && k < 3; ++k)
      {
        const EdgeKey e = keyOf(v[k], v[(k + 1) % 3]);
        if (mayCut(e))
        {
          out.emplace(e, -1);
        }
      }
    }
    return out;
  }

  void markEnds(const Middles &middle)
  {
    isEnd_.assign(pts().size(), 0);
    for (const auto &[edge, unused] : middle)
    {
      const auto [i, j] = endsOf(edge);
      isEnd_[at(i)] = isEnd_[at(j)] = 1;
    }
  }

  // Quick no: a cut edge has both ends marked.
  [[nodiscard]] bool mayBeCut(const Triangle &t) const
  {
    return isEnd_[at(t.a)] + isEnd_[at(t.b)] + isEnd_[at(t.c)] >= 2;
  }

  bool cutOnce()
  {
    Middles middle = edgesToCut();
    markEnds(middle);
    dropFlipped(middle);
    placeMiddles(middle);
    std::vector<Triangle> next;
    std::vector<int> from;
    std::vector<char> fresh;
    for (std::size_t f = 0; f < faces().size(); ++f)
    {
      if (!mayBeCut(faces()[f]))
      {
        next.push_back(faces()[f]);
        from.push_back(out_.fromFace[f]);
        fresh.push_back(0);
        continue;
      }
      const std::vector<Triangle> pieces = piecesOf(faces()[f], middlesOf(cornersOf(faces()[f]), middle));
      next.insert(next.end(), pieces.begin(), pieces.end());
      from.insert(from.end(), pieces.size(), out_.fromFace[f]);
      fresh.insert(fresh.end(), pieces.size(), pieces.size() > 1 ? 1 : 0);
    }
    out_.tin.ct.mesh.triangles = std::move(next);
    out_.fromFace = std::move(from);
    fresh_ = std::move(fresh);
    return !middle.empty();
  }

  // Half of a sum of two coordinates, halves to the even number: the same whichever end comes first and however the
  // chart is turned by right angles.
  static std::int64_t halfOf(std::int64_t sum)
  {
    const std::int64_t down = sum >> 1;
    return (sum & 1) != 0 && (down & 1) != 0 ? down + 1 : down;
  }

  [[nodiscard]] Point middleOf(EdgeKey e) const
  {
    const auto [i, j] = endsOf(e);
    const Point a = pts()[at(i)];
    const Point b = pts()[at(j)];
    return {halfOf(a.x + b.x), halfOf(a.y + b.y)};
  }

  // The middle lies on the grid and not quite on the edge. In a needle that can turn a piece over: leave its edges.
  void dropFlipped(Middles &middle) const
  {
    for (bool again = true; again;)
    {
      again = false;
      for (const Triangle &t : faces())
      {
        if (mayBeCut(t) && flips(t, middle))
        {
          const Corners v = cornersOf(t);
          for (std::size_t k = 0; k < 3; ++k)
          {
            again = middle.erase(keyOf(v[k], v[(k + 1) % 3])) > 0 || again;
          }
        }
      }
    }
  }

  // Whether a piece of the face, as it would be cut, has no area or lies the wrong way round.
  [[nodiscard]] bool flips(const Triangle &t, const Middles &middle) const
  {
    const Corners v = cornersOf(t);
    std::array<Point, 6> p{};
    Corners m{};
    for (std::size_t k = 0; k < 3; ++k)
    {
      const EdgeKey e = keyOf(v[k], v[(k + 1) % 3]);
      m[k] = middle.count(e) > 0 ? static_cast<int>(3 + k) : -1;
      p[k] = pts()[at(v[k])];
      p[3 + k] = middleOf(e);
    }
    const std::vector<Triangle> pieces = piecesOf({0, 1, 2}, m);
    return pieces.size() > 1 && std::any_of(pieces.begin(), pieces.end(), [&p](const Triangle &q)
                                            { return orient2d(p[at(q.a)], p[at(q.b)], p[at(q.c)]) <= 0; });
  }

  void placeMiddles(Middles &middle)
  {
    for (std::size_t f = 0; f < faces().size(); ++f)
    {
      const Corners v = cornersOf(faces()[f]);
      for (std::size_t k = 0; k < 3 && mayBeCut(faces()[f]); ++k)
      {
        const auto it = middle.find(keyOf(v[k], v[(k + 1) % 3]));
        if (it != middle.end() && it->second < 0)
        {
          const Point p = middleOf(it->first);
          it->second = static_cast<int>(pts().size());
          out_.tin.ct.mesh.vertices.push_back(p);
          out_.tin.depth.push_back(cloughTocherMicrosAt(patch_[at(out_.fromFace[f])], p));
          if (!in_.limited.empty())
          {
            out_.tin.limited.push_back(limitedFace(out_.fromFace[f]) ? 1 : 0);
          }
        }
      }
    }
  }

  // Where the limiter decided a corner, it decided the patch.
  [[nodiscard]] bool limitedFace(int face) const
  {
    const Corners v = cornersOf(in_.ct.mesh.triangles[at(face)]);
    return std::any_of(v.begin(), v.end(), [&](int i) { return in_.limited[at(i)] != 0; });
  }

  // The vertices in the middle of the edges of a face, -1 where the edge is not cut.
  static Corners middlesOf(const Corners &v, const Middles &middle)
  {
    Corners m{};
    for (std::size_t k = 0; k < 3; ++k)
    {
      const auto it = middle.find(keyOf(v[k], v[(k + 1) % 3]));
      m[k] = it == middle.end() ? -1 : it->second;
    }
    return m;
  }

  // One, two or three cut edges give two, three or four pieces.
  static std::vector<Triangle> piecesOf(const Triangle &t, const Corners &m)
  {
    const Corners v = cornersOf(t);
    const auto cuts = std::count_if(m.begin(), m.end(), [](int i) { return i >= 0; });
    if (cuts == 0)
    {
      return {t};
    }
    if (cuts == 3)
    {
      return {{v[0], m[0], m[2]}, {m[0], v[1], m[1]}, {m[2], m[1], v[2]}, {m[0], m[1], m[2]}};
    }
    // With one cut start at the edge that has it, with two at the edge that has none.
    const auto first = std::find_if(m.begin(), m.end(), [cuts](int i) { return (i >= 0) == (cuts == 1); });
    const auto k = static_cast<std::size_t>(first - m.begin());
    const int a = v[k];
    const int b = v[(k + 1) % 3];
    const int c = v[(k + 2) % 3];
    if (cuts == 1)
    {
      return {{a, m[k], c}, {m[k], b, c}};
    }
    return {{a, b, m[(k + 1) % 3]}, {a, m[(k + 1) % 3], m[(k + 2) % 3]}, {m[(k + 2) % 3], m[(k + 1) % 3], c}};
  }

  [[nodiscard]] const std::vector<Triangle> &faces() const { return out_.tin.ct.mesh.triangles; }
  [[nodiscard]] const std::vector<Point> &pts() const { return out_.tin.ct.mesh.vertices; }

  const TinField &in_;
  DrawParams params_;
  DrawnTin out_;
  std::vector<std::array<CloughTocherMicro, 3>> patch_; // by face of the input
  std::vector<EdgeKey> whole_;                          // never cut
  std::vector<char> isEnd_;                             // by vertex: of an edge that is to be cut
  std::vector<char> fresh_;                             // by drawn face: made by the last cut, so not yet looked at
};

// By vertex: how far it stands out where every neighbour is deeper (positive) or every one is shallower (negative),
// else 0. A level edge is neither.
std::vector<double> extremaOf(const TinField &tin)
{
  std::vector<double> least(tin.depth.size(), kInf);
  std::vector<double> most(tin.depth.size(), -kInf);
  for (const Triangle &t : tin.ct.mesh.triangles)
  {
    const Corners v = cornersOf(t);
    for (std::size_t k = 0; k < 3; ++k)
    {
      for (const int w : {v[(k + 1) % 3], v[(k + 2) % 3]})
      {
        const double rise = tin.depth[at(w)] - tin.depth[at(v[k])];
        least[at(v[k])] = std::min(least[at(v[k])], rise);
        most[at(v[k])] = std::max(most[at(v[k])], rise);
      }
    }
  }
  std::vector<double> out(tin.depth.size(), 0.0);
  for (std::size_t i = 0; i < out.size(); ++i)
  {
    const bool used = std::isfinite(least[i]);
    out[i] = used && least[i] >= kFlatM ? least[i] : (used && most[i] <= -kFlatM ? most[i] : 0.0);
  }
  return out;
}

// Some faces of a TIN as a TIN of their own.
struct Part
{
  TinField tin;
  std::vector<bool> undrawn;
  std::vector<int> face;   // of the whole, by face
  std::vector<int> vertex; // of the whole, by vertex
};

// Adds the faces that share a vertex with those marked, `rings` times.
void grow(const TinField &tin, int rings, std::vector<char> &marked)
{
  for (int r = 0; r < rings; ++r)
  {
    std::vector<char> touched(tin.depth.size(), 0);
    const auto touchedAt = [&touched](int v) { return touched[at(v)] != 0; };
    for (std::size_t f = 0; f < marked.size(); ++f)
    {
      const Corners v = cornersOf(tin.ct.mesh.triangles[f]);
      std::for_each(v.begin(), v.end(), [&](int i) { touched[at(i)] |= marked[f]; });
    }
    for (std::size_t f = 0; f < marked.size(); ++f)
    {
      const Corners v = cornersOf(tin.ct.mesh.triangles[f]);
      marked[f] = std::any_of(v.begin(), v.end(), touchedAt) ? 1 : 0;
    }
  }
}

// Copies the marked faces with their vertices and slopes. Returns the number of every vertex in the part, or -1.
std::vector<int> copyMarked(const TinField &tin, const std::vector<char> &marked, Part &out)
{
  std::vector<int> number(tin.depth.size(), -1);
  const auto numbered = [&](int v)
  {
    int &n = number[at(v)];
    if (n < 0)
    {
      n = static_cast<int>(out.vertex.size());
      out.vertex.push_back(v);
      out.tin.ct.mesh.vertices.push_back(tin.ct.mesh.vertices[at(v)]);
      out.tin.depth.push_back(tin.depth[at(v)]);
    }
    return n;
  };
  for (std::size_t f = 0; f < marked.size(); ++f)
  {
    if (marked[f] != 0)
    {
      const Corners v = cornersOf(tin.ct.mesh.triangles[f]);
      const auto slope = tin.slope.begin() + static_cast<std::ptrdiff_t>(3 * f);
      out.tin.ct.mesh.triangles.push_back({numbered(v[0]), numbered(v[1]), numbered(v[2])});
      out.tin.slope.insert(out.tin.slope.end(), slope, slope + 3);
      out.face.push_back(static_cast<int>(f));
    }
  }
  return number;
}

Part partOf(const TinField &tin, const std::vector<char> &marked, const DrawParams &draw)
{
  Part out;
  const std::vector<int> number = copyMarked(tin, marked, out);
  for (const int f : out.face)
  {
    out.undrawn.push_back(draw.undrawn != nullptr && !draw.undrawn->empty() && (*draw.undrawn)[at(f)]);
  }
  for (const ConstraintSegment &c : tin.ct.constrained)
  {
    if (number[at(c.u)] >= 0 && number[at(c.v)] >= 0)
    {
      out.tin.ct.constrained.push_back({number[at(c.u)], number[at(c.v)], c.wall});
    }
  }
  return out;
}

// Finds the faces round a top or a bottom that the flat triangles do not have, as the surface is drawn.
class ExtremaWatch
{
public:
  ExtremaWatch(const TinField &tin, const DrawParams &draw)
      : tin_(tin), draw_(draw), flat_(extremaOf(tin)), worst_(tin.ct.mesh.triangles.size(), 0.0)
  {
    for (const ConstraintSegment &c : tin.ct.constrained)
    {
      flat_[at(c.u)] = flat_[at(c.v)] = kInf; // charted
    }
  }

  // Looks again where `slope` differs from what it was: a face is cut twice at most, so only the two rings around it
  // can be drawn otherwise. The rim of the part is not cut as in the whole, and lies two rings farther out.
  void look(const std::vector<Slope> &before)
  {
    std::vector<char> seen(worst_.size(), 1);
    for (std::size_t f = 0; f < seen.size() && !before.empty(); ++f)
    {
      const auto k = static_cast<std::ptrdiff_t>(3 * f);
      seen[f] = std::equal(before.begin() + k, before.begin() + k + 3, tin_.slope.begin() + k) ? 0 : 1;
    }
    grow(tin_, 2, seen);
    std::vector<char> drawnToo = seen;
    grow(tin_, 2, drawnToo);
    const Part part = partOf(tin_, drawnToo, draw_);
    DrawParams draw = draw_;
    draw.undrawn = &part.undrawn;
    judge(part, seen, drawTin(part.tin, draw));
  }

  [[nodiscard]] std::vector<int> faces() const
  {
    std::vector<int> out;
    for (std::size_t f = 0; f < worst_.size(); ++f)
    {
      if (worst_[f] > 0.0)
      {
        out.push_back(static_cast<int>(f));
      }
    }
    return out;
  }

  // How far the worst one stands out from the vertex next to it in depth.
  [[nodiscard]] double worstM() const { return *std::max_element(worst_.begin(), worst_.end()); }

private:
  void judge(const Part &part, const std::vector<char> &seen, const DrawnTin &drawn)
  {
    std::vector<double> now = extremaOf(drawn.tin);
    for (std::size_t i = 0; i < part.vertex.size(); ++i)
    {
      now[i] = flat_[at(part.vertex[i])] == 0.0 ? now[i] : 0.0;
    }
    for (std::size_t f = 0; f < seen.size(); ++f)
    {
      worst_[f] = seen[f] != 0 ? 0.0 : worst_[f];
    }
    for (std::size_t d = 0; d < drawn.fromFace.size(); ++d)
    {
      const std::size_t f = at(part.face[at(drawn.fromFace[d])]);
      const Corners v = cornersOf(drawn.tin.ct.mesh.triangles[d]);
      if (seen[f] != 0)
      {
        worst_[f] = std::max({worst_[f], std::abs(now[at(v[0])]), std::abs(now[at(v[1])]), std::abs(now[at(v[2])])});
      }
    }
  }

  const TinField &tin_;
  const DrawParams &draw_;
  std::vector<double> flat_;  // by vertex
  std::vector<double> worst_; // by face
};

} // namespace

CurvingStats curveTin(TinField &tin, const std::vector<bool> &land, const std::vector<double> &levels,
                      const DrawParams &draw)
{
  tin.slope.clear();
  CurvingStats stats;
  if (tin.ct.mesh.triangles.empty())
  {
    return stats;
  }
  Patches patches({&tin, &land, &levels});
  ExtremaWatch watch(tin, draw);
  // Every round takes a step on every bad face, and a face has three of them, so this ends.
  for (bool again = true; again; ++stats.extremaRounds)
  {
    patches.limit(stats);
    const std::vector<Slope> before = std::exchange(tin.slope, patches.slopes());
    watch.look(before);
    const std::vector<int> bad = watch.faces();
    stats.extremaLeft = static_cast<int>(bad.size());
    stats.extremaWorstM = watch.worstM();
    LL_LOG("curved", "round=%d faces with a new top or bottom=%zu worst=%.6f", stats.extremaRounds, bad.size(),
           stats.extremaWorstM);
    again = std::count_if(bad.begin(), bad.end(), [&](int f) { return patches.tighten(f); }) > 0;
  }
  return stats;
}

DrawnTin drawTin(const TinField &tin, const DrawParams &params)
{
  if (!tin.slope.empty())
  {
    return Cutter(tin, params).run();
  }
  DrawnTin same{tin, std::vector<int>(tin.ct.mesh.triangles.size())};
  std::iota(same.fromFace.begin(), same.fromFace.end(), 0);
  return same;
}

} // namespace leadline
