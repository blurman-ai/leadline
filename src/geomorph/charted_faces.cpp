#include "geomorph/charted_faces.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <iterator>
#include <limits>
#include <queue>

#include "cdt.h"
#include "chart_reader.h"
#include "geomorph/ring_topology.h"
#include "predicates.h"

namespace leadline
{

namespace
{

constexpr double kUnknown = std::numeric_limits<double>::quiet_NaN();
constexpr double kNoLimit = std::numeric_limits<double>::infinity();
constexpr int kDry = std::numeric_limits<int>::max() - 1; // part of the faces without water
using Ends = std::pair<std::pair<std::int64_t, std::int64_t>, std::pair<std::int64_t, std::int64_t>>;

Ends endsOf(Point a, Point b)
{
  const std::pair<std::int64_t, std::int64_t> p{a.x, a.y};
  const std::pair<std::int64_t, std::int64_t> q{b.x, b.y};
  return std::minmax(p, q);
}

// Depth of every charted isobath segment; of two on one place the shallower.
std::map<Ends, double> levelsOf(const SparseChart &chart)
{
  std::map<Ends, double> out;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      const auto [it, fresh] = out.emplace(endsOf(s.a, s.b), c.level);
      it->second = std::min(it->second, c.level);
    }
  }
  return out;
}

constexpr int kSlope = std::numeric_limits<int>::max(); // the part of a face that passes the level

} // namespace

ChartedFaces::ChartedFaces(const TinField &base, const SparseChart &chart, std::vector<char> water)
    : base_(base), dcel_(buildDcel(base.ct)), water_(std::move(water)), around_(base.ct.mesh.vertices.size()),
      edgeOf_(base.ct.mesh.triangles.size(), -1), drawn_(base.ct.mesh.vertices.size(), 0)
{
  collectLines(chart);
  collectLevels();
  for (std::size_t f = 0; f < base.ct.mesh.triangles.size(); ++f)
  {
    const Triangle &t = base.ct.mesh.triangles[f];
    for (const int v : {t.a, t.b, t.c})
    {
      around_[static_cast<std::size_t>(v)].push_back(static_cast<int>(f));
    }
  }
  for (std::size_t h = 0; h < dcel_.halfEdges.size(); ++h)
  {
    if (dcel_.halfEdges[h].face >= 0)
    {
      edgeOf_[static_cast<std::size_t>(dcel_.halfEdges[h].face)] = static_cast<int>(h);
    }
  }
  collectShots();
}

void ChartedFaces::collectLines(const SparseChart &chart)
{
  const std::map<Ends, double> levels = levelsOf(chart);
  for (const ConstraintSegment &c : base_.ct.constrained)
  {
    const auto u = static_cast<std::size_t>(c.u);
    const auto v = static_cast<std::size_t>(c.v);
    drawn_[u] = drawn_[v] = 1;
    lines_.emplace_back(base_.ct.mesh.vertices[u], base_.ct.mesh.vertices[v]);
    // A piece of a segment that the triangulation has split is not found; its deeper end is not on a shallower line.
    const auto known = levels.find(endsOf(lines_.back().first, lines_.back().second));
    const auto [least, most] = std::minmax(base_.depth[u], base_.depth[v]);
    const double ofEnds = c.wall ? least : most;
    lineDepth_.push_back(known != levels.end() && !c.wall ? known->second : ofEnds);
  }
  lineIndex_.build(lines_);
  lineLevels_ = lineDepth_;
  std::sort(lineLevels_.begin(), lineLevels_.end());
  lineLevels_.erase(std::unique(lineLevels_.begin(), lineLevels_.end()), lineLevels_.end());
}

void ChartedFaces::collectLevels()
{
  std::map<std::pair<int, int>, double> levels;
  for (std::size_t i = 0; i < lines_.size(); ++i)
  {
    levels.emplace(std::minmax(base_.ct.constrained[i].u, base_.ct.constrained[i].v), lineDepth_[i]);
  }
  for (const HalfEdge &he : dcel_.halfEdges)
  {
    const int to = dcel_.halfEdges[static_cast<std::size_t>(he.next)].origin;
    const auto it = he.constrained ? levels.find(std::minmax(he.origin, to)) : levels.end();
    edgeLevel_.push_back(it != levels.end() ? it->second : kNoLimit);
  }
}

void ChartedFaces::collectShots()
{
  for (const HalfEdge &he : dcel_.halfEdges)
  {
    const int to = dcel_.halfEdges[static_cast<std::size_t>(he.next)].origin;
    if (!he.constrained && he.origin < to && drawn_[static_cast<std::size_t>(he.origin)] != 0 &&
        drawn_[static_cast<std::size_t>(to)] != 0)
    {
      shots_.emplace_back(dcel_.vertices[static_cast<std::size_t>(he.origin)],
                          dcel_.vertices[static_cast<std::size_t>(to)]);
      shotDepth_.emplace_back(base_.depth[static_cast<std::size_t>(he.origin)],
                              base_.depth[static_cast<std::size_t>(to)]);
    }
  }
  cut_.assign(shots_.size(), 0);
  shotIndex_.build(shots_);
}

double ChartedFaces::depthAt(Point p) { return sampleDepth(base_, dcel_, p, last_).value_or(kUnknown); }

// Touching counts: the middle of a channel is made of midpoints of such edges, so a vertex often lies on one.
ChartedFaces::Shot ChartedFaces::shotAcross(Point a, Point b, double level) const
{
  Shot worst = Shot::None;
  const auto look = [&](std::size_t i)
  {
    const bool wall = shotDepth_[i].first <= level;
    const bool slope = wall != (shotDepth_[i].second <= level);
    if (cut_[i] == 0 && !slope && segmentsTouch(a, b, shots_[i].first, shots_[i].second))
    {
      worst = wall ? Shot::Walls : std::max(worst, Shot::Inside);
    }
    return worst == Shot::Walls;
  };
  static_cast<void>(shotIndex_.anyAlong(a, b, look));
  return worst;
}

void ChartedFaces::cut(Point a, Point b)
{
  const auto mark = [&](std::size_t i)
  {
    cut_[i] = cut_[i] != 0 || segmentsTouch(a, b, shots_[i].first, shots_[i].second) ? 1 : 0;
    return false; // go on to the next one
  };
  static_cast<void>(shotIndex_.anyAlong(a, b, mark));
}

std::optional<double> ChartedFaces::without(Point sounding)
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

double ChartedFaces::limitAt(Point p, double level)
{
  std::set<int> corners;
  for (const int f : facesAt(p))
  {
    const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(f)];
    corners.insert({t.a, t.b, t.c});
  }
  if (corners.empty())
  {
    return kUnknown;
  }
  double least = kNoLimit;     // of all corners
  double lineLeast = kNoLimit; // of those on lines
  double lineMost = -kNoLimit;
  for (const int corner : corners)
  {
    const auto i = static_cast<std::size_t>(corner);
    const double z = base_.depth[i];
    least = std::min(least, z);
    lineLeast = drawn_[i] != 0 ? std::min(lineLeast, z) : lineLeast;
    lineMost = drawn_[i] != 0 ? std::max(lineMost, z) : lineMost;
  }
  if (lineMost <= level)
  {
    return kNoLimit;
  }
  const double inside = least < lineMost ? -kNoLimit : kUnknown;
  return lineLeast <= level ? lineMost : inside;
}

double ChartedFaces::lineAcross(Point a, Point b, double level) const
{
  double out = kNoLimit;
  const auto look = [&](std::size_t i)
  {
    if (lineDepth_[i] >= level && lineDepth_[i] < out && segmentsTouch(a, b, lines_[i].first, lines_[i].second))
    {
      out = lineDepth_[i];
    }
    return false; // go on to the next one
  };
  static_cast<void>(lineIndex_.anyAlong(a, b, look));
  return out;
}

bool ChartedFaces::besideShallower(Point p, double depth)
{
  const auto shallower = [&](int v)
  { return drawn_[static_cast<std::size_t>(v)] != 0 && base_.depth[static_cast<std::size_t>(v)] < depth; };
  const std::vector<int> faces = facesAt(p);
  return std::any_of(faces.begin(), faces.end(),
                     [&](int f)
                     {
                       const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(f)];
                       return shallower(t.a) || shallower(t.b) || shallower(t.c);
                     });
}

std::set<int> ChartedFaces::waterOf(const std::vector<Point> &ring, double level)
{
  const std::vector<int> &part = partsAt(level);
  std::set<int> out;
  for (std::size_t i = 0; i < ring.size(); ++i)
  {
    const int from = vertexAt(ring[i]);
    const Point to = ring[(i + 1) % ring.size()];
    if (from < 0)
    {
      continue;
    }
    for (const int f : around_[static_cast<std::size_t>(from)])
    {
      if (base_.ct.mesh.vertices[static_cast<std::size_t>(opposite(f, from).first)] == to)
      {
        out.insert(part[static_cast<std::size_t>(f)]);
      }
    }
  }
  out.erase(kDry);
  return out;
}

bool ChartedFaces::inParts(Point p, const std::set<int> &parts, double level)
{
  const std::vector<int> &part = partsAt(level);
  const std::vector<int> faces = facesAt(p);
  return !faces.empty() && std::all_of(faces.begin(), faces.end(),
                                       [&](int f) { return parts.count(part[static_cast<std::size_t>(f)]) > 0; });
}

const std::vector<int> &ChartedFaces::partsAt(double level)
{
  const auto [it, fresh] = parts_.try_emplace(level);
  std::vector<int> &part = it->second;
  if (fresh)
  {
    part.assign(base_.ct.mesh.triangles.size(), -1);
    std::transform(water_.begin(), water_.end(), part.begin(), [](char wet) { return wet != 0 ? -1 : kDry; });
    spreadParts(part, level);
  }
  return part;
}

// A triangle with one corner deeper than the level and one shallower is the slope that the line runs along. Where the
// line is not drawn there, at a steep wall or at the frame, it is still no way from one side of the line to the other.
const std::vector<int> &ChartedFaces::watersAt(double level)
{
  const auto [it, fresh] = waters_.try_emplace(level);
  std::vector<int> &part = it->second;
  if (fresh)
  {
    for (const Triangle &t : base_.ct.mesh.triangles)
    {
      const auto [least, most] =
          std::minmax({base_.depth[static_cast<std::size_t>(t.a)], base_.depth[static_cast<std::size_t>(t.b)],
                       base_.depth[static_cast<std::size_t>(t.c)]});
      part.push_back(least < level && most > level ? kSlope : -1);
    }
    spreadParts(part, level);
  }
  return part;
}

double ChartedFaces::lineBetween(Point sounding, const std::vector<Point> &places, double from, double to,
                                 const Within &within)
{
  const auto first = std::lower_bound(lineLevels_.begin(), lineLevels_.end(), from);
  const auto last = std::lower_bound(first, lineLevels_.end(), to);
  const auto found = std::find_if(first, last, [&](double level) { return !joined(sounding, places, level, within); });
  return found == last ? kNoLimit : *found;
}

// All faces at one of the places can be reached from the sounding. The parts of the whole chart rule most out at once.
bool ChartedFaces::joined(Point sounding, const std::vector<Point> &places, double level, const Within &within)
{
  const std::vector<int> &water = watersAt(level);
  const auto partOf = [&](int f) { return water[static_cast<std::size_t>(f)]; };
  std::vector<int> open = facesAt(sounding);
  open.erase(std::remove_if(open.begin(), open.end(), [&](int f) { return partOf(f) == kSlope; }), open.end());
  std::set<int> parts;
  std::transform(open.begin(), open.end(), std::inserter(parts, parts.end()), partOf);
  const auto anyPlace = [&](const std::function<bool(int)> &reached)
  {
    return std::any_of(places.begin(), places.end(),
                       [&](Point p)
                       {
                         const std::vector<int> at = facesAt(p);
                         return !at.empty() && std::all_of(at.begin(), at.end(), reached);
                       });
  };
  if (!anyPlace([&](int f) { return parts.count(partOf(f)) > 0; }))
  {
    return false;
  }
  const std::set<int> seen =
      reachedFrom(open, level, [&](int f) { return partOf(f) != kSlope && within(cornersOf(f)); });
  return anyPlace([&](int f) { return seen.count(f) > 0; });
}

// The faces of `open` and all that can be reached from them over faces that `takes` takes.
std::set<int> ChartedFaces::reachedFrom(std::vector<int> open, double level,
                                        const std::function<bool(int)> &takes) const
{
  std::set<int> seen(open.begin(), open.end());
  while (!open.empty())
  {
    const int face = open.back();
    open.pop_back();
    for (const int next : nextTo(face, level))
    {
      if (seen.count(next) == 0 && takes(next))
      {
        seen.insert(next);
        open.push_back(next);
      }
    }
  }
  return seen;
}

std::array<Point, 3> ChartedFaces::cornersOf(int face) const
{
  const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = base_.ct.mesh.vertices;
  return {v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]};
}

// Numbers every face that has no part yet.
void ChartedFaces::spreadParts(std::vector<int> &part, double level) const
{
  for (std::size_t f = 0; f < part.size(); ++f)
  {
    if (part[f] < 0)
    {
      spreadPart(part, static_cast<int>(f), level);
    }
  }
}

// Gives the number of its first face to everything that can be reached from it.
void ChartedFaces::spreadPart(std::vector<int> &part, int from, double level) const
{
  std::vector<int> open{from};
  part[static_cast<std::size_t>(from)] = from;
  while (!open.empty())
  {
    const int face = open.back();
    open.pop_back();
    for (const int next : nextTo(face, level))
    {
      if (part[static_cast<std::size_t>(next)] < 0)
      {
        part[static_cast<std::size_t>(next)] = from;
        open.push_back(next);
      }
    }
  }
}

// Sides that have been reached on the way through a part of the water; a side has the larger number of its half-edges.
struct ChartedFaces::Walk
{
  struct Stop
  {
    double way = kNoLimit;
    int from = -1;
  };
  Point start;
  const std::set<int> &parts;
  double level;
  std::map<int, Stop> stops;
  std::priority_queue<std::pair<double, int>, std::vector<std::pair<double, int>>, std::greater<>> open;
};

Point ChartedFaces::middleOf(int side) const
{
  const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(side)];
  const Point p = dcel_.vertices[static_cast<std::size_t>(he.origin)];
  const Point q = dcel_.vertices[static_cast<std::size_t>(dcel_.halfEdges[static_cast<std::size_t>(he.next)].origin)];
  return {(p.x + q.x) / 2, (p.y + q.y) / 2};
}

// From the side `from`, or from the start if it is -1, to the open sides of a face.
void ChartedFaces::enter(Walk &walk, int face, int from)
{
  if (walk.parts.count(partsAt(walk.level)[static_cast<std::size_t>(face)]) == 0)
  {
    return;
  }
  const Point at = from < 0 ? walk.start : middleOf(from);
  const double before = from < 0 ? 0.0 : walk.stops[from].way;
  int h = edgeOf_[static_cast<std::size_t>(face)];
  for (int k = 0; k < 3; ++k)
  {
    const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(h)];
    const int side = std::max(h, he.twin);
    const double way = before + dist(at, middleOf(h));
    if (he.twin >= 0 && edgeLevel_[static_cast<std::size_t>(h)] > walk.level && way < walk.stops[side].way)
    {
      walk.stops[side] = {way, from};
      walk.open.emplace(way, side);
    }
    h = he.next;
  }
}

std::vector<Point> ChartedFaces::wayTo(const Walk &walk, int side) const
{
  std::vector<Point> out;
  for (int s = side; s >= 0; s = walk.stops.at(s).from)
  {
    out.push_back(middleOf(s));
  }
  std::reverse(out.begin(), out.end());
  return out;
}

std::vector<Point> ChartedFaces::wayAround(Point a, Point b, const std::set<int> &parts, double level)
{
  Walk walk{a, parts, level, {}, {}};
  for (const int f : facesAt(a))
  {
    enter(walk, f, -1);
  }
  const std::vector<int> goal = facesAt(b);
  while (!walk.open.empty())
  {
    const auto [way, side] = walk.open.top();
    walk.open.pop();
    if (way > walk.stops[side].way)
    {
      continue;
    }
    for (const int h : {side, dcel_.halfEdges[static_cast<std::size_t>(side)].twin})
    {
      const int face = dcel_.halfEdges[static_cast<std::size_t>(h)].face;
      if (std::find(goal.begin(), goal.end(), face) != goal.end())
      {
        return wayTo(walk, side);
      }
      enter(walk, face, side);
    }
  }
  return {};
}

// The faces beside one that no line at `level` or shallower divides from it.
std::vector<int> ChartedFaces::nextTo(int face, double level) const
{
  std::vector<int> out;
  int h = edgeOf_[static_cast<std::size_t>(face)];
  for (int k = 0; k < 3; ++k)
  {
    const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(h)];
    const int next = he.twin >= 0 ? dcel_.halfEdges[static_cast<std::size_t>(he.twin)].face : -1;
    if (next >= 0 && edgeLevel_[static_cast<std::size_t>(h)] > level)
    {
      out.push_back(next);
    }
    h = he.next;
  }
  return out;
}

// Depth at `p` over the triangulated hole with the given rim.
std::optional<double> ChartedFaces::depthOver(const std::map<int, int> &ids, const std::vector<ConstraintSegment> &rim,
                                              Point p) const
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

// Side of a triangle that faces its corner `vertex`, counter-clockwise.
std::pair<int, int> ChartedFaces::opposite(int face, int vertex) const
{
  const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(face)];
  if (t.a == vertex)
  {
    return {t.b, t.c};
  }
  return t.b == vertex ? std::pair{t.c, t.a} : std::pair{t.a, t.b};
}

int ChartedFaces::faceAt(Point p)
{
  const int face = locateFace(dcel_, p, last_);
  last_ = face >= 0 ? face : last_;
  return face;
}

// All faces that hold `p`: two on an edge, the whole fan at a vertex. One of them alone would depend on where the last
// search ended.
std::vector<int> ChartedFaces::facesAt(Point p)
{
  const int vertex = vertexAt(p);
  if (vertex >= 0)
  {
    return around_[static_cast<std::size_t>(vertex)];
  }
  const int face = faceAt(p);
  std::vector<int> out;
  if (face < 0)
  {
    return out;
  }
  out.push_back(face);
  int h = edgeOf_[static_cast<std::size_t>(face)];
  for (int k = 0; k < 3; ++k)
  {
    const HalfEdge &he = dcel_.halfEdges[static_cast<std::size_t>(h)];
    const int to = dcel_.halfEdges[static_cast<std::size_t>(he.next)].origin;
    const bool on = orient2d(dcel_.vertices[static_cast<std::size_t>(he.origin)],
                             dcel_.vertices[static_cast<std::size_t>(to)], p) == 0;
    if (on && he.twin >= 0 && dcel_.halfEdges[static_cast<std::size_t>(he.twin)].face >= 0)
    {
      out.push_back(dcel_.halfEdges[static_cast<std::size_t>(he.twin)].face);
    }
    h = he.next;
  }
  return out;
}

int ChartedFaces::vertexAt(Point p)
{
  const int face = faceAt(p);
  if (face < 0)
  {
    return -1;
  }
  const Triangle &t = base_.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::array<int, 3> corners{t.a, t.b, t.c};
  const auto it = std::find_if(corners.begin(), corners.end(),
                               [&](int v) { return base_.ct.mesh.vertices[static_cast<std::size_t>(v)] == p; });
  return it == corners.end() ? -1 : *it;
}

} // namespace leadline
