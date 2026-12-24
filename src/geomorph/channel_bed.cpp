#include "geomorph/channel_bed.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <tuple>
#include <utility>

#include "cdt.h"
#include "chart_reader.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "geomorph/segment_index.h"
#include "interpolate/sample.h"
#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();

// Closed ring edge i runs from ring[i] to the next vertex.
std::vector<std::pair<Point, Point>> ringEdges(const std::vector<Point> &ring)
{
  std::vector<std::pair<Point, Point>> out;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    out.emplace_back(ring[i], ring[(i + 1) % ring.size()]);
  }
  return out;
}

AreaIndex insideOf(const std::vector<Point> &ring)
{
  std::vector<AreaIndex::Edge> boundary;
  for (const auto &[a, b] : ringEdges(ring))
  {
    boundary.push_back({a, b, 0});
  }
  return AreaIndex(boundary);
}

// Constrained triangulation of the ring alone; `first` gives the first ring index of every vertex.
struct RingMesh
{
  ConstrainedTriangulation ct;
  std::vector<int> first;
};

RingMesh triangulateRing(const std::vector<Point> &ring)
{
  RingMesh out;
  std::map<std::pair<std::int64_t, std::int64_t>, int> ids;
  std::vector<Point> points;
  std::vector<int> at;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const auto [it, fresh] = ids.emplace(std::make_pair(ring[i].x, ring[i].y), static_cast<int>(points.size()));
    if (fresh)
    {
      points.push_back(ring[i]);
      out.first.push_back(static_cast<int>(i));
    }
    at.push_back(it->second);
  }
  std::vector<ConstraintSegment> edges;
  for (std::size_t i = 0; i < at.size(); ++i)
  {
    const int next = at[(i + 1) % at.size()];
    if (at[i] != next)
    {
      edges.push_back({at[i], next, false});
    }
  }
  out.ct = delaunayConstrained(points, edges);
  return out;
}

// A clear line across the water from one bank to the other, as ring indices.
using Chord = std::pair<int, int>;

std::vector<Chord> chordsAcross(const IsobathPair &pair)
{
  const RingMesh ring = triangulateRing(pair.ring);
  const AreaIndex water = insideOf(pair.ring);
  const int far = static_cast<int>(pair.farEnd);
  const int count = static_cast<int>(pair.ring.size());
  std::set<Chord> found;
  const std::vector<Point> &v = ring.ct.mesh.vertices;
  for (const Triangle &t : ring.ct.mesh.triangles)
  {
    if (!water.holdsCentroid(v[t.a], v[t.b], v[t.c]))
    {
      continue;
    }
    for (const auto &[p, q] : {std::pair{t.a, t.b}, std::pair{t.b, t.c}, std::pair{t.c, t.a}})
    {
      const auto [a, b] = std::minmax(ring.first[static_cast<std::size_t>(p)], ring.first[static_cast<std::size_t>(q)]);
      if (a < far && b >= far && b - a != 1 && b - a != count - 1)
      {
        found.insert({a, b});
      }
    }
  }
  // The near bank runs away from the near end and the far bank comes back, so a - b grows along the channel.
  std::vector<Chord> out(found.begin(), found.end());
  std::sort(out.begin(), out.end(), [](const Chord &p, const Chord &q)
            { return std::make_tuple(p.first - p.second, p.first) < std::make_tuple(q.first - q.second, q.first); });
  return out;
}

// Midpoint of a chord and the width of the channel there.
struct Midpoint
{
  Point at;
  double width = 0.0;
};

std::vector<Midpoint> midpointsOf(const IsobathPair &pair)
{
  std::vector<Midpoint> out;
  for (const auto &[a, b] : chordsAcross(pair))
  {
    const Point p = pair.ring[static_cast<std::size_t>(a)];
    const Point q = pair.ring[static_cast<std::size_t>(b)];
    const Point m{(p.x + q.x) / 2, (p.y + q.y) / 2};
    if (out.empty() || out.back().at != m)
    {
      out.push_back({m, dist(p, q)});
    }
  }
  return out;
}

// From every midpoint to the farthest one within half a width that the walls do not hide.
std::vector<Point> middleLine(const IsobathPair &pair)
{
  const std::vector<Midpoint> middle = midpointsOf(pair);
  const std::vector<std::pair<Point, Point>> walls = ringEdges(pair.ring);
  SegmentIndex index;
  index.build(walls);
  const auto seen = [&](Point p, Point q)
  {
    return !index.anyAlong(p, q,
                           [&](std::size_t i) { return segProperlyCross(p, q, walls[i].first, walls[i].second); });
  };
  std::vector<Point> line;
  for (std::size_t i = 0; i < middle.size();)
  {
    line.push_back(middle[i].at);
    std::size_t next = i + 1;
    for (std::size_t j = i + 2; j < middle.size() && dist(middle[i].at, middle[j].at) <= 0.5 * middle[i].width; ++j)
    {
      next = seen(middle[i].at, middle[j].at) ? j : next;
    }
    i = next;
  }
  return line;
}

// Closest place on points[from..to): distance and position along it.
struct Foot
{
  double distance = std::numeric_limits<double>::infinity();
  double along = 0.0;
};

Foot footOn(const std::vector<Point> &points, std::size_t from, std::size_t to, Point p)
{
  Foot best;
  double before = 0.0;
  for (std::size_t i = from; i + 1 < to; ++i)
  {
    const double length = dist(points[i], points[i + 1]);
    const double vx = static_cast<double>(points[i + 1].x - points[i].x);
    const double vy = static_cast<double>(points[i + 1].y - points[i].y);
    const double wx = static_cast<double>(p.x - points[i].x);
    const double wy = static_cast<double>(p.y - points[i].y);
    const double t = length > 0.0 ? std::clamp((wx * vx + wy * vy) / (length * length), 0.0, 1.0) : 0.0;
    const double d = std::hypot(wx - t * vx, wy - t * vy);
    if (d < best.distance)
    {
      best = {d, before + t * length};
    }
    before += length;
  }
  return best;
}

// One sounding of a channel: place along the bed, depth below the walls, and the height of the section where it was
// taken, 1 on the middle and 0 at a wall.
struct Reading
{
  Point at;
  double along = 0.0;
  double below = 0.0;
  double section = 1.0;
  double width = 0.0; // of the channel there
};

std::vector<Reading> readingsOf(const SparseChart &chart, const IsobathPair &pair, const std::vector<Point> &line)
{
  const auto [left, right] =
      std::minmax_element(pair.ring.begin(), pair.ring.end(), [](Point a, Point b) { return a.x < b.x; });
  const RingRegion water(pair.ring);
  std::vector<Reading> out;
  for (const Sounding &s : chart.soundings)
  {
    if (s.depth <= pair.level || s.pos.x < left->x || s.pos.x > right->x || water.side(s.pos) != RingSide::Inside)
    {
      continue;
    }
    const double a = footOn(pair.ring, 0, pair.farEnd, s.pos).distance;
    const double b = footOn(pair.ring, pair.farEnd, pair.ring.size(), s.pos).distance;
    const double offset = std::isfinite(a + b) ? std::abs(a - b) / (a + b) : 0.0;
    out.push_back(
        {s.pos, footOn(line, 0, line.size(), s.pos).along, s.depth - pair.level, 1.0 - offset * offset, a + b});
  }
  std::sort(out.begin(), out.end(), [](const Reading &p, const Reading &q)
            { return std::tie(p.along, p.below, p.section) < std::tie(q.along, q.below, q.section); });
  return out;
}

struct Profile
{
  std::vector<double> depth;  // on the middle, at every reading
  std::vector<double> missed; // at every reading, how far off the profile without that reading is
  double error = std::numeric_limits<double>::infinity();
};

// The tridiagonal system of a profile, eliminated from both ends.
struct ProfileSystem
{
  std::vector<double> tie; // from a reading to the next one
  std::vector<double> diag;
  std::vector<double> down;
  std::vector<double> up;
  std::vector<double> y;
};

ProfileSystem eliminate(const std::vector<Reading> &r, double smoothing)
{
  const std::size_t n = r.size();
  ProfileSystem out{std::vector<double>(n), std::vector<double>(n), {}, {}, std::vector<double>(n)};
  const double unit = smoothing * (r.back().along - r.front().along + 1.0) / static_cast<double>(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    out.tie[i] = i + 1 < n ? unit / std::max(1.0, r[i + 1].along - r[i].along) : 0.0;
    // The floor keeps readings at a wall from making the system singular; they still say nothing.
    out.diag[i] = std::max(1e-6, r[i].section * r[i].section) + out.tie[i] + (i > 0 ? out.tie[i - 1] : 0.0);
  }
  out.down = out.up = out.diag;
  out.y[0] = r[0].section * r[0].below;
  for (std::size_t i = 1; i < n; ++i)
  {
    out.down[i] -= out.tie[i - 1] * out.tie[i - 1] / out.down[i - 1];
    out.y[i] = r[i].section * r[i].below + out.tie[i - 1] / out.down[i - 1] * out.y[i - 1];
    out.up[n - 1 - i] -= out.tie[n - 1 - i] * out.tie[n - 1 - i] / out.up[n - i];
  }
  return out;
}

// Depth D of the middle at the readings: least sum of (below - D section)^2 + smoothing * integral of D'^2. The two
// eliminations also give the diagonal of the inverse, and that the leave-one-out error.
Profile fitProfile(const std::vector<Reading> &r, double smoothing)
{
  const std::size_t n = r.size();
  const ProfileSystem sys = eliminate(r, smoothing);
  Profile out{std::vector<double>(n), std::vector<double>(n), 0.0};
  for (std::size_t i = n; i-- > 0;)
  {
    out.depth[i] = (sys.y[i] + (i + 1 < n ? sys.tie[i] * out.depth[i + 1] : 0.0)) / sys.down[i];
    const double leverage = r[i].section * r[i].section / (sys.down[i] + sys.up[i] - sys.diag[i]);
    out.missed[i] = (r[i].below - out.depth[i] * r[i].section) / std::max(1e-9, 1.0 - leverage);
    out.error += out.missed[i] * out.missed[i] / static_cast<double>(n);
  }
  return out;
}

Profile bestProfile(const std::vector<Reading> &readings)
{
  Profile best;
  for (int half = -8; half <= 6; ++half) // half decades from 1e-4 to 1e3
  {
    Profile trial = fitProfile(readings, std::pow(10.0, 0.5 * half));
    if (trial.error < best.error)
    {
      best = std::move(trial);
    }
  }
  return best;
}

double profileAt(const std::vector<Reading> &r, const Profile &profile, double along)
{
  const auto next =
      std::lower_bound(r.begin(), r.end(), along, [](const Reading &p, double value) { return p.along < value; });
  if (next == r.begin())
  {
    return profile.depth.front();
  }
  if (next == r.end())
  {
    return profile.depth.back();
  }
  const auto i = static_cast<std::size_t>(next - r.begin());
  const double t = (along - r[i - 1].along) / (r[i].along - r[i - 1].along);
  return profile.depth[i - 1] + t * (profile.depth[i] - profile.depth[i - 1]);
}

// The chart as charted, asked for the triangle at a place.
class ChartedFaces
{
public:
  explicit ChartedFaces(const TinField &base)
      : base_(base), dcel_(buildDcel(base.ct)), drawn_(base.ct.mesh.vertices.size(), 0)
  {
    for (const ConstraintSegment &c : base.ct.constrained)
    {
      drawn_[static_cast<std::size_t>(c.u)] = 1;
      drawn_[static_cast<std::size_t>(c.v)] = 1;
    }
    around_.resize(base.ct.mesh.vertices.size());
    for (std::size_t f = 0; f < base.ct.mesh.triangles.size(); ++f)
    {
      const Triangle &t = base.ct.mesh.triangles[f];
      for (const int v : {t.a, t.b, t.c})
      {
        around_[static_cast<std::size_t>(v)].push_back(static_cast<int>(f));
      }
    }
    for (const HalfEdge &he : dcel_.halfEdges)
    {
      const int to = dcel_.halfEdges[static_cast<std::size_t>(he.next)].origin;
      if (!he.constrained && he.origin < to && drawn_[static_cast<std::size_t>(he.origin)] != 0 &&
          drawn_[static_cast<std::size_t>(to)] != 0)
      {
        shots_.emplace_back(dcel_.vertices[static_cast<std::size_t>(he.origin)],
                            dcel_.vertices[static_cast<std::size_t>(to)]);
      }
    }
    shotIndex_.build(shots_);
  }

  [[nodiscard]] double depthAt(Point p) { return sampleDepth(base_, dcel_, p, last_).value_or(kUnknown); }

  // a->b crosses a triangle edge that joins two vertices of charted lines without being a line itself.
  [[nodiscard]] bool crossesShot(Point a, Point b) const
  {
    return shotIndex_.anyAlong(a, b, [&](std::size_t i)
                               { return segProperlyCross(a, b, shots_[i].first, shots_[i].second); });
  }

  // Depth of the chart at a sounding if it had not been taken: its triangles are replaced by the constrained Delaunay
  // triangulation of the hole they leave. Nothing for a sounding on a line or on the hull.
  [[nodiscard]] std::optional<double> without(Point sounding)
  {
    const int vertex = vertexAt(sounding);
    if (vertex < 0 || drawn_[static_cast<std::size_t>(vertex)] != 0)
    {
      return std::nullopt;
    }
    std::map<int, int> ids; // vertices of the rim
    const auto idOf = [&](int v) { return ids.emplace(v, static_cast<int>(ids.size())).first->second; };
    std::vector<ConstraintSegment> rim;
    for (const int f : around_[static_cast<std::size_t>(vertex)])
    {
      const auto [a, b] = opposite(f, vertex);
      const int from = idOf(a);
      rim.push_back({from, idOf(b), false});
    }
    return ids.size() == rim.size() && ids.size() >= 3 ? depthOver(ids, rim, sounding) : std::nullopt;
  }

  // A line of the chart deeper than `level` holds a corner of the triangle at `p`.
  [[nodiscard]] bool shapedBelow(Point p, double level)
  {
    const int face = locateFace(dcel_, p, last_);
    if (face < 0)
    {
      return true;
    }
    last_ = face;
    const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(face)];
    const std::array<int, 3> corners{t.a, t.b, t.c};
    return std::any_of(corners.begin(), corners.end(),
                       [&](int c)
                       {
                         const auto i = static_cast<std::size_t>(c);
                         return drawn_[i] != 0 && base_.depth[i] > level;
                       });
  }

private:
  // Depth at `p` over the triangulated hole with the given rim.
  [[nodiscard]] std::optional<double> depthOver(const std::map<int, int> &ids,
                                                const std::vector<ConstraintSegment> &rim, Point p) const
  {
    std::vector<Point> points(ids.size());
    TinField hole;
    hole.depth.resize(ids.size());
    for (const auto &[v, id] : ids)
    {
      points[static_cast<std::size_t>(id)] = base_.ct.mesh.vertices[static_cast<std::size_t>(v)];
      hole.depth[static_cast<std::size_t>(id)] = base_.depth[static_cast<std::size_t>(v)];
    }
    hole.ct = delaunayConstrained(points, rim);
    return sampleDepth(hole, buildDcel(hole.ct), p);
  }

  // Side of triangle `f` that faces its corner `vertex`.
  [[nodiscard]] std::pair<int, int> opposite(int f, int vertex) const
  {
    const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(f)];
    if (t.a == vertex)
    {
      return {t.b, t.c};
    }
    return t.b == vertex ? std::pair{t.c, t.a} : std::pair{t.a, t.b};
  }

  [[nodiscard]] int vertexAt(Point p)
  {
    const int face = locateFace(dcel_, p, last_);
    if (face < 0)
    {
      return -1;
    }
    last_ = face;
    const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(face)];
    const std::array<int, 3> corners{t.a, t.b, t.c};
    const auto it = std::find_if(corners.begin(), corners.end(),
                                 [&](int v) { return base_.ct.mesh.vertices[static_cast<std::size_t>(v)] == p; });
    return it == corners.end() ? -1 : *it;
  }

  const TinField &base_;
  Dcel dcel_;
  std::vector<std::vector<int>> around_; // per vertex: its triangles
  std::vector<char> drawn_;
  std::vector<std::pair<Point, Point>> shots_;
  SegmentIndex shotIndex_;
  int last_ = 0;
};

// The soundings of the channel, each left out in turn, are told no worse by the profile than by the chart's own
// triangles. One sounding cannot be left out; then the profile stands, because the triangles alone dam the channel.
bool tellsMore(const std::vector<Reading> &readings, const Profile &profile, double level, ChartedFaces &faces)
{
  double ofProfile = 0.0;
  double ofChart = 0.0;
  for (std::size_t i = 0; readings.size() > 1 && i < readings.size(); ++i)
  {
    if (const std::optional<double> z = faces.without(readings[i].at))
    {
      const double off = level + readings[i].below - *z;
      ofProfile += profile.missed[i] * profile.missed[i];
      ofChart += off * off;
    }
  }
  return ofProfile <= ofChart;
}

// The pieces of the line that keep edges from joining charted lines, without depths.
std::vector<ChannelBed> guardsOf(const std::vector<Point> &line, const ChartedFaces &faces)
{
  std::vector<ChannelBed> out;
  bool open = false;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    const bool needed = faces.crossesShot(line[i], line[i + 1]);
    if (needed && !open)
    {
      out.push_back({{line[i]}, {kUnknown}, {}});
    }
    if (needed)
    {
      out.back().line.push_back(line[i + 1]);
      out.back().depth.push_back(kUnknown);
    }
    open = needed;
  }
  return out;
}

// Between two readings the bed is told by both. Past the outermost ones a reading speaks for one width of the channel,
// as a sounding does for the sections of a pair (#255).
bool withinReach(const std::vector<Reading> &r, double along)
{
  return along >= r.front().along - r.front().width && along <= r.back().along + r.back().width;
}

std::vector<double> depthsOn(const std::vector<Point> &line, const std::vector<Reading> &readings,
                             const Profile &profile, double level, ChartedFaces &faces)
{
  const double deepest = std::max_element(readings.begin(), readings.end(),
                                          [](const Reading &a, const Reading &b) { return a.below < b.below; })
                             ->below;
  std::vector<double> out;
  double along = 0.0;
  for (std::size_t i = 0; i < line.size(); ++i)
  {
    along += i > 0 ? dist(line[i - 1], line[i]) : 0.0;
    out.push_back(!withinReach(readings, along) || faces.shapedBelow(line[i], level)
                      ? kUnknown
                      : level + std::min(deepest, profileAt(readings, profile, along)));
  }
  return out;
}

std::vector<ChannelBed> bedsIn(const SparseChart &chart, const IsobathPair &pair, ChartedFaces &faces)
{
  const std::vector<Point> line = middleLine(pair);
  if (line.size() < 2)
  {
    return {};
  }
  const std::vector<Reading> readings = readingsOf(chart, pair, line);
  if (!readings.empty())
  {
    const Profile profile = bestProfile(readings);
    if (tellsMore(readings, profile, pair.level, faces))
    {
      return {{line, depthsOn(line, readings, profile, pair.level, faces), {}}};
    }
  }
  return guardsOf(line, faces);
}

} // namespace

std::vector<ChannelBed> findChannelBeds(const SparseChart &chart, const TinField &base,
                                        const std::vector<IsobathPair> &pairs)
{
  std::vector<ChannelBed> out;
  std::optional<ChartedFaces> faces;
  for (const IsobathPair &pair : pairs)
  {
    if (pair.channel >= 0 && pair.outer < 0 && pair.ring.size() >= 4)
    {
      if (!faces)
      {
        faces.emplace(base);
      }
      std::vector<ChannelBed> found = bedsIn(chart, pair, *faces);
      for (ChannelBed &bed : found)
      {
        std::transform(bed.line.begin(), bed.line.end(), std::back_inserter(bed.charted),
                       [&](Point p) { return faces->depthAt(p); });
      }
      std::move(found.begin(), found.end(), std::back_inserter(out));
    }
  }
  return out;
}

} // namespace leadline
