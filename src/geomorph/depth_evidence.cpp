#include "geomorph/depth_evidence.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <map>
#include <utility>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "chart_quantizer.h"
#include "depare_contour.h"
#include "interpolate/sample.h"
#include "predicates.h"

namespace leadline
{

namespace
{

using Vec2 = std::array<double, 2>;

double length(Vec2 a, Vec2 b) { return std::hypot(b[0] - a[0], b[1] - a[1]); }

double distanceTo(const SegmentIndex &index, Vec2 p)
{
  Vec2 nearest{};
  return index.nearest(p, nearest) ? length(p, nearest) : -1.0;
}

SparseChart linesOf(const SparseChart &chart)
{
  SparseChart lines = chart;
  lines.soundings.clear();
  lines.depare.clear();
  return lines;
}

// Exact for grid points and the quarters between two of them, which is where an isobath along a charted one is sampled.
bool liesOn(const Segment &s, Vec2 grid)
{
  const auto quarters = [](Point p) { return Point{4 * p.x, 4 * p.y}; };
  const Point p{static_cast<std::int64_t>(std::llround(4.0 * grid[0])),
                static_cast<std::int64_t>(std::llround(4.0 * grid[1]))};
  const Point a = quarters(s.a);
  const Point b = quarters(s.b);
  const auto [left, right] = std::minmax(a.x, b.x);
  const auto [low, high] = std::minmax(a.y, b.y);
  return static_cast<double>(p.x) == 4.0 * grid[0] && static_cast<double>(p.y) == 4.0 * grid[1] && p.x >= left &&
         p.x <= right && p.y >= low && p.y <= high && orient2d(a, b, p) == 0;
}

std::vector<Segment> restoredSegmentsOf(const SparseChart &chart)
{
  std::vector<Segment> out;
  for (const Contour &c : chart.contours)
    for (const Segment &s : c.segments)
      if (s.restored)
        out.push_back(s);
  return out;
}

bool coversExact(const Segment &s, const Point &p)
{
  return orient2d(s.a, s.b, p) == 0 && p.x >= std::min(s.a.x, s.b.x) && p.x <= std::max(s.a.x, s.b.x) &&
         p.y >= std::min(s.a.y, s.b.y) && p.y <= std::max(s.a.y, s.b.y);
}

bool onRestoredSegment(const std::vector<Segment> &restored, const Point &a, const Point &b)
{
  return std::any_of(restored.begin(), restored.end(),
                     [&](const Segment &s) { return coversExact(s, a) && coversExact(s, b); });
}

int find(std::vector<int> &parent, int i)
{
  while (parent[static_cast<std::size_t>(i)] != i)
  {
    int &up = parent[static_cast<std::size_t>(i)];
    up = parent[static_cast<std::size_t>(up)];
    i = up;
  }
  return i;
}

} // namespace

const char *evidenceName(EvidenceClass evidence)
{
  constexpr std::array<const char *, 4> kNames = {"assumed", "bounded", "measured", "land"};
  return kNames.at(static_cast<std::size_t>(evidence));
}

DepthEvidenceMap::DepthEvidenceMap(const SparseChart &chart) : quant_(quantizerFromChart(chart))
{
  const SparseChart model = withRestoredIsobaths(chart);
  restoredIsobathSegments_ = restoredSegmentsOf(model);
  const SparseChart onlyLines = linesOf(model);
  const CdtInput lines = cdtInputFromChart(onlyLines);
  if (lines.nodes.size() >= 3)
  {
    ct_ = delaunayConstrained(lines.nodes, lines.constraints);
    dcel_ = buildDcel(ct_);
  }
  std::vector<Segment> grid;
  std::vector<std::pair<Vec2, Vec2>> metres;
  for (const ConstraintSegment &c : lines.constraints)
  {
    const Point a = lines.nodes[static_cast<std::size_t>(c.u)];
    const Point b = lines.nodes[static_cast<std::size_t>(c.v)];
    grid.push_back({a, b});
    metres.emplace_back(world(a), world(b));
  }
  lines_ = indexHardLines(std::move(grid));
  linesWorld_.build(metres);
  setLevels(onlyLines, lines);
  splitWaters();
  fillSoundings(model);
  fillIsobaths();
  judge();
}

std::array<double, 2> DepthEvidenceMap::world(std::array<double, 2> g) const
{
  return {gridToWorldX(quant_, g[0]), gridToWorldY(quant_, g[1])};
}

std::array<double, 2> DepthEvidenceMap::world(Point p) const { return {quant_.toWorldX(p.x), quant_.toWorldY(p.y)}; }

namespace
{

struct LineLevel
{
  double level = 0.0;
  bool isobath = false;
};

using LevelAt = std::map<std::pair<std::int64_t, std::int64_t>, LineLevel>;

// An isobath keeps its level where it touches a quay or the coast; the shallower one wins where two meet.
LevelAt levelsOf(const SparseChart &chart)
{
  LevelAt out;
  for (const Contour &c : chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      for (const Point p : {s.a, s.b})
      {
        LineLevel &here = out.emplace(std::make_pair(p.x, p.y), LineLevel{c.level, true}).first->second;
        here.level = std::min(here.level, c.level);
      }
    }
  }
  for (const Wall &w : chart.walls)
  {
    for (const Point p : w.type == WallType::Coastline ? w.line : std::vector<Point>{})
    {
      out.emplace(std::make_pair(p.x, p.y), LineLevel{});
    }
  }
  return out;
}

} // namespace

void DepthEvidenceMap::setLevels(const SparseChart &chart, const CdtInput &lines)
{
  const LevelAt levels = levelsOf(chart);
  for (const Point p : lines.nodes)
  {
    const auto it = levels.find({p.x, p.y});
    level_.push_back(it == levels.end() ? std::numeric_limits<double>::quiet_NaN() : it->second.level);
    onIsobath_.push_back(it != levels.end() && it->second.isobath);
  }
}

// Faces joined over free edges are one water. The open rim of the triangulation joins the water outside it.
void DepthEvidenceMap::splitWaters()
{
  const int faces = static_cast<int>(ct_.mesh.triangles.size());
  std::vector<int> parent(static_cast<std::size_t>(faces) + 1);
  for (int f = 0; f <= faces; ++f)
  {
    parent[static_cast<std::size_t>(f)] = f;
  }
  for (const HalfEdge &e : dcel_.halfEdges)
  {
    if (!e.constrained)
    {
      const int other = e.twin < 0 ? faces : dcel_.halfEdges[static_cast<std::size_t>(e.twin)].face;
      parent[static_cast<std::size_t>(find(parent, e.face))] = find(parent, other);
    }
  }
  std::map<int, int> number;
  waterOf_.resize(static_cast<std::size_t>(faces) + 1);
  for (int f = 0; f <= faces; ++f)
  {
    const auto next = static_cast<int>(number.size());
    waterOf_[static_cast<std::size_t>(f)] = number.emplace(find(parent, f), next).first->second;
  }
  waters_.resize(number.size());
}

void DepthEvidenceMap::fillSoundings(const SparseChart &chart)
{
  const int outside = static_cast<int>(ct_.mesh.triangles.size());
  int hint = 0;
  for (const Sounding &s : chart.soundings)
  {
    if (s.role == SoundingRole::Cartographic)
    {
      const int f = outside > 0 ? locateFace(dcel_, s.pos, hint) : -1;
      hint = std::max(f, 0);
      const int water = waterOf_[static_cast<std::size_t>(f < 0 ? outside : f)];
      waters_[static_cast<std::size_t>(water)].soundings.push_back(world(s.pos));
    }
  }
  for (Water &water : waters_)
  {
    std::vector<std::pair<Vec2, Vec2>> points;
    for (const Vec2 p : water.soundings)
    {
      points.emplace_back(p, p);
    }
    water.soundingIndex.build(points);
  }
}

void DepthEvidenceMap::fillIsobaths()
{
  std::vector<std::vector<std::pair<Vec2, Vec2>>> isobaths(waters_.size());
  for (const HalfEdge &e : dcel_.halfEdges)
  {
    const auto a = static_cast<std::size_t>(e.origin);
    const auto b = static_cast<std::size_t>(dcel_.halfEdges[static_cast<std::size_t>(e.next)].origin);
    if (e.constrained && !e.wall && onIsobath_[a] != 0 && onIsobath_[b] != 0 &&
        !onRestoredSegment(restoredIsobathSegments_, dcel_.vertices[a], dcel_.vertices[b]))
    {
      const int water = waterOf_[static_cast<std::size_t>(e.face)];
      isobaths[static_cast<std::size_t>(water)].emplace_back(world(dcel_.vertices[a]), world(dcel_.vertices[b]));
      waters_[static_cast<std::size_t>(water)].isobaths.push_back({dcel_.vertices[a], dcel_.vertices[b]});
    }
  }
  for (std::size_t w = 0; w < waters_.size(); ++w)
  {
    waters_[w].isobathIndex.build(isobaths[w]);
  }
}

double DepthEvidenceMap::levelStep(int face, bool withShore) const
{
  double low = std::numeric_limits<double>::infinity();
  double high = -low;
  const Triangle &t = ct_.mesh.triangles[static_cast<std::size_t>(face)];
  for (const int corner : {t.a, t.b, t.c})
  {
    const auto v = static_cast<std::size_t>(corner);
    if (std::isfinite(level_[v]) && (withShore || onIsobath_[v] != 0))
    {
      low = std::min(low, level_[v]);
      high = std::max(high, level_[v]);
    }
  }
  return std::max(high - low, 0.0);
}

// The angle at corner k of the triangle is over 135 degrees. Products of grid differences, so equal scales of the axes
// give the exact sign; a side without length has no such angle.
bool DepthEvidenceMap::isBlunt(const std::array<Point, 3> &corner, std::size_t k) const
{
  const Point o = corner.at(k);
  const Point a = corner.at((k + 1) % 3);
  const Point b = corner.at((k + 2) % 3);
  const auto product = [](std::int64_t p, std::int64_t q) { return static_cast<double>(p) * static_cast<double>(q); };
  const double ratio = quant_.scaleX() / quant_.scaleY();
  const double dot = product(a.x - o.x, b.x - o.x) / ratio + product(a.y - o.y, b.y - o.y) * ratio;
  const double cross = product(a.x - o.x, b.y - o.y) - product(a.y - o.y, b.x - o.x);
  return dot < 0.0 && std::abs(cross) < -dot;
}

// The face in front of a flat one that lies in a mere bend of a line, or -1.
int DepthEvidenceMap::acrossBend(int face) const
{
  const auto half = [&](std::size_t k) { return dcel_.halfEdges[3 * static_cast<std::size_t>(face) + k]; };
  std::array<Point, 3> corner;
  for (std::size_t k = 0; k < 3; ++k)
  {
    corner.at(k) = dcel_.vertices[static_cast<std::size_t>(half(k).origin)];
  }
  for (std::size_t k = 0; k < 3; ++k)
  {
    const HalfEdge opposite = half((k + 1) % 3);
    if (isBlunt(corner, k) && !opposite.constrained && opposite.twin >= 0)
    {
      return dcel_.halfEdges[static_cast<std::size_t>(opposite.twin)].face;
    }
  }
  return -1;
}

// Twice the distance from the middle of a free edge to the nearest line; the widest place of the face counts.
double DepthEvidenceMap::widthAt(int face) const
{
  double width = 0.0;
  for (int k = 0; k < 3; ++k)
  {
    const HalfEdge &e = dcel_.halfEdges[static_cast<std::size_t>(3 * face + k)];
    if (!e.constrained)
    {
      const Vec2 a = world(dcel_.vertices[static_cast<std::size_t>(e.origin)]);
      const Vec2 b =
          world(dcel_.vertices[static_cast<std::size_t>(dcel_.halfEdges[static_cast<std::size_t>(e.next)].origin)]);
      width = std::max(width, 2.0 * distanceTo(linesWorld_, {(a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0}));
    }
  }
  return width;
}

void DepthEvidenceMap::judge()
{
  const int faces = static_cast<int>(ct_.mesh.triangles.size());
  for (int f = 0; f < faces; ++f)
  {
    int at = f;
    int before = -1;
    while (levelStep(at, true) == 0.0)
    {
      const int next = acrossBend(at);
      if (next < 0 || next == before)
      {
        break;
      }
      before = at;
      at = next;
    }
    DepthEvidence here;
    here.stepM = levelStep(at, false);
    here.ground = here.stepM > 0.0 ? EvidenceClass::Bounded : EvidenceClass::Assumed;
    here.shoreStrip = here.stepM == 0.0 && levelStep(at, true) > 0.0;
    here.widthM = widthAt(at);
    ground_.push_back(here);
  }
}

// Exactly 0 on a charted isobath, whatever the metres round to; -1 without one.
double DepthEvidenceMap::isobathDistance(const Water &water, std::array<double, 2> grid) const
{
  Vec2 nearest{};
  std::size_t id = 0;
  if (!water.isobathIndex.nearestWithId(world(grid), nearest, id))
  {
    return -1.0;
  }
  return liesOn(water.isobaths[id], grid) ? 0.0 : length(world(grid), nearest);
}

// Distance from `grid` to the nearest sounding that no charted line hides from `eye`, a point beside it in the water.
double DepthEvidenceMap::soundingDistance(const Water &water, std::array<double, 2> grid, Point eye,
                                          double reachM) const
{
  const auto visible = [&](std::size_t i)
  { return closureClear(eye, quant_.toGrid(water.soundings[i][0], water.soundings[i][1]), lines_); };
  return water.soundingIndex.nearestAccepted(world(grid), reachM, visible);
}

DepthEvidence DepthEvidenceMap::at(std::array<double, 2> q, std::array<double, 2> inWater, int &hint) const
{
  const auto faces = static_cast<int>(ground_.size());
  const Point p{static_cast<std::int64_t>(std::llround(inWater[0])),
                static_cast<std::int64_t>(std::llround(inWater[1]))};
  const int face = faces > 0 ? locateFace(dcel_, p, std::clamp(hint, 0, faces - 1)) : -1;
  hint = face < 0 ? hint : face; // from outside the lines the way back is short
  const Water &water = waters_[static_cast<std::size_t>(waterOf_[static_cast<std::size_t>(face < 0 ? faces : face)])];
  DepthEvidence out;
  if (face >= 0)
  {
    out = ground_[static_cast<std::size_t>(face)];
  }
  out.isobathM = isobathDistance(water, q);
  // A sounding holds for about one width; beyond three it weighs less than e^-9.
  const double reach = out.widthM > 0.0 ? 3.0 * out.widthM : std::numeric_limits<double>::infinity();
  out.soundingM = soundingDistance(water, q, p, reach);
  return out;
}

} // namespace leadline
