#include "geomorph/channel_middle.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include "cdt.h"
#include "geomorph/isobath_channels.h"
#include "geomorph/ring_topology.h"
#include "geomorph/segment_index.h"
#include "predicates.h"

namespace leadline
{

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

namespace
{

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

double widthAt(const IsobathPair &pair, Point p)
{
  return footOn(pair.ring, 0, pair.farEnd, p).distance + footOn(pair.ring, pair.farEnd, pair.ring.size(), p).distance;
}

// Appends the way from a to b in steps of at most a quarter of the width: a longer edge makes slivers with the mesh.
void stepTo(Point b, double width, std::vector<Point> &line)
{
  constexpr double kMostSteps = 64.0;
  const Point a = line.back();
  const double steps = width > 0.0 ? std::clamp(std::ceil(4.0 * dist(a, b) / width), 1.0, kMostSteps) : 1.0;
  const auto n = static_cast<std::int64_t>(steps);
  for (std::int64_t k = 1; k <= n; ++k)
  {
    const Point p{a.x + (b.x - a.x) * k / n, a.y + (b.y - a.y) * k / n};
    if (p != line.back())
    {
      line.push_back(p);
    }
  }
}

} // namespace

ChannelMiddle channelMiddle(const IsobathPair &pair)
{
  ChannelMiddle out;
  for (const Point p : middleLine(pair))
  {
    if (out.at.empty())
    {
      out.at.push_back(p);
      continue;
    }
    stepTo(p, std::min(widthAt(pair, out.at.back()), widthAt(pair, p)), out.at);
  }
  double along = 0.0;
  for (std::size_t i = 0; i < out.at.size(); ++i)
  {
    along += i > 0 ? dist(out.at[i - 1], out.at[i]) : 0.0;
    out.along.push_back(along);
    out.width.push_back(widthAt(pair, out.at[i]));
  }
  return out;
}

} // namespace leadline
