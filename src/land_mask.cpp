#include "land_mask.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "chart_ops.h"
#include "predicates.h"
#include "profile/profiler.h"

namespace leadline
{

namespace
{

using Bbox = LandQuery::Box;

void grow(Bbox &b, const Point &p)
{
  b.minx = std::min(b.minx, static_cast<double>(p.x));
  b.miny = std::min(b.miny, static_cast<double>(p.y));
  b.maxx = std::max(b.maxx, static_cast<double>(p.x));
  b.maxy = std::max(b.maxy, static_cast<double>(p.y));
}

Bbox areaBbox(const LandArea &area)
{
  Bbox b;
  for (const Segment &s : area.boundary)
  {
    grow(b, s.a);
    grow(b, s.b);
  }
  return b;
}

// Point inside a bbox (inclusive, tiny pad for points exactly on a ring edge).
bool inBbox(const Bbox &b, double x, double y)
{
  constexpr double kPad = 1e-6;
  return x >= b.minx - kPad && x <= b.maxx + kPad && y >= b.miny - kPad && y <= b.maxy + kPad;
}

// Even-odd ray-cast for one LandArea (exterior + hole segments in one list).
bool insideArea(const LandArea &area, double qx, double qy) { return boundaryContainsPoint(area.boundary, qx, qy); }

// Even-odd ray-cast of q against the boundary scaled by `scale`, exact.
bool insideScaled(const std::vector<Segment> &boundary, const Point &q, std::int64_t scale)
{
  bool inside = false;
  for (const Segment &s : boundary)
  {
    const Point a{scale * s.a.x, scale * s.a.y};
    const Point b{scale * s.b.x, scale * s.b.y};
    if ((a.y > q.y) != (b.y > q.y) && (orient2d(a, b, q) > 0) == (b.y > a.y))
    {
      inside = !inside;
    }
  }
  return inside;
}

bool onBoundary(const std::vector<Segment> &boundary, const Point &q)
{
  return std::any_of(boundary.begin(), boundary.end(),
                     [&q](const Segment &s)
                     {
                       return orient2d(s.a, s.b, q) == 0 && std::min(s.a.x, s.b.x) <= q.x &&
                              q.x <= std::max(s.a.x, s.b.x) && std::min(s.a.y, s.b.y) <= q.y &&
                              q.y <= std::max(s.a.y, s.b.y);
                     });
}

int slabOf(double y, double miny, double slabH, int nSlabs)
{
  return std::clamp(static_cast<int>(std::floor((y - miny) / slabH)), 0, nSlabs - 1);
}

LandQuery::YSlabs buildYSlabs(const LandArea &area, const Bbox &box)
{
  LandQuery::YSlabs out;
  constexpr std::size_t kMinSegs = 64;
  if (area.boundary.size() < kMinSegs || box.maxy <= box.miny)
  {
    return out;
  }
  const int nSlabs = static_cast<int>(std::clamp<std::size_t>(area.boundary.size() / 8, 16, 1024));
  out.miny = box.miny;
  out.slabH = (box.maxy - box.miny) / static_cast<double>(nSlabs);
  out.slabs.resize(static_cast<std::size_t>(nSlabs));
  for (const Segment &s : area.boundary)
  {
    const double lo = static_cast<double>(std::min(s.a.y, s.b.y));
    const double hi = static_cast<double>(std::max(s.a.y, s.b.y));
    const int k0 = slabOf(lo, out.miny, out.slabH, nSlabs);
    const int k1 = slabOf(hi, out.miny, out.slabH, nSlabs);
    for (int k = k0; k <= k1; ++k)
    {
      out.slabs[static_cast<std::size_t>(k)].push_back(s);
    }
  }
  return out;
}

} // namespace

LandQuery::LandQuery(const std::vector<LandArea> &land) : land_(&land)
{
  LL_PROFILE_SCOPE("land_query.build");
  boxes_.reserve(land.size());
  slabs_.reserve(land.size());
  for (const LandArea &a : land)
  {
    boxes_.push_back(areaBbox(a));
    slabs_.push_back(buildYSlabs(a, boxes_.back()));
  }
}

const std::vector<Segment> &LandQuery::boundaryAt(std::size_t area, double y) const
{
  const YSlabs &ys = slabs_[area];
  return ys.slabs.empty()
             ? (*land_)[area].boundary
             : ys.slabs[static_cast<std::size_t>(slabOf(y, ys.miny, ys.slabH, static_cast<int>(ys.slabs.size())))];
}

bool LandQuery::contains(double x, double y) const
{
  LL_PROFILE_SCOPE("land_query.contains");
  for (std::size_t i = 0; i < land_->size(); ++i)
  {
    if (inBbox(boxes_[i], x, y) && boundaryContainsPoint(boundaryAt(i, y), x, y))
    {
      return true;
    }
  }
  return false;
}

bool LandQuery::containsCentroid(const std::array<Point, 3> &t) const
{
  // Three times the centroid is a grid point; the boundary is scaled alike, so every sign is exact.
  const Point q{t[0].x + t[1].x + t[2].x, t[0].y + t[1].y + t[2].y};
  const double x = static_cast<double>(q.x) / 3.0;
  const double y = static_cast<double>(q.y) / 3.0;
  for (std::size_t i = 0; i < land_->size(); ++i)
  {
    if (inBbox(boxes_[i], x, y) && insideScaled(boundaryAt(i, y), q, 3))
    {
      return true;
    }
  }
  return false;
}

bool LandQuery::covers(Point q) const
{
  const double x = static_cast<double>(q.x);
  const double y = static_cast<double>(q.y);
  for (std::size_t i = 0; i < land_->size(); ++i)
  {
    if (inBbox(boxes_[i], x, y) && (insideScaled(boundaryAt(i, y), q, 1) || onBoundary(boundaryAt(i, y), q)))
    {
      return true;
    }
  }
  return false;
}

bool LandQuery::contains(Point q) const { return contains(static_cast<double>(q.x), static_cast<double>(q.y)); }

namespace
{

enum class Contact : std::uint8_t
{
  Interior, // the segment enters the open triangle
  Touch,    // it meets the closed triangle: a shared corner or a shared edge counts
};

// Both ends beyond one side of the CCW triangle, or the triangle on one side of the line: for a segment and a
// triangle these four lines are all that can separate them (separating axes, Gottschalk et al. 1996).
bool separated(const Segment &s, const std::array<Point, 3> &t, Contact contact)
{
  const int touch = contact == Contact::Touch ? 0 : 1;
  int left = -1;
  int right = -1;
  for (std::size_t i = 0; i < 3; ++i)
  {
    const Point &u = t[i];
    const Point &v = t[(i + 1) % 3];
    if (std::max(orient2d(u, v, s.a), orient2d(u, v, s.b)) < touch)
    {
      return true;
    }
    const int o = orient2d(s.a, s.b, u);
    left = std::max(left, o);
    right = std::max(right, -o);
  }
  return s.a != s.b && std::min(left, right) < touch;
}

// Uniform-grid index over land boundary segments. A sampled-point test misses a thin island that
// lies wholly inside one (possibly large) TIN face; this catches every face the land polygon
// actually overlaps, without an O(faces x segments) scan.
class LandSegmentIndex
{
public:
  explicit LandSegmentIndex(const std::vector<LandArea> &land)
  {
    const Bbox all = collectSegments(land);
    if (segs_.empty())
    {
      return;
    }
    initGrid(all);
  }

  [[nodiscard]] bool meets(const std::array<Point, 3> &t, Contact contact) const
  {
    const auto &[a, b, c] = t;
    if (segs_.empty())
    {
      return false;
    }
    ++stamp_;
    const int cx0 = cellX(std::min({a.x, b.x, c.x}));
    const int cx1 = cellX(std::max({a.x, b.x, c.x}));
    const int cy0 = cellY(std::min({a.y, b.y, c.y}));
    const int cy1 = cellY(std::max({a.y, b.y, c.y}));
    for (int cy = cy0; cy <= cy1; ++cy)
    {
      for (int cx = cx0; cx <= cx1; ++cx)
      {
        if (cellHits(cx, cy, t, contact))
        {
          return true;
        }
      }
    }
    return false;
  }

private:
  [[nodiscard]] Bbox collectSegments(const std::vector<LandArea> &land)
  {
    Bbox all;
    for (const LandArea &area : land)
    {
      for (const Segment &s : area.boundary)
      {
        segs_.push_back(&s);
        grow(all, s.a);
        grow(all, s.b);
      }
    }
    return all;
  }

  void initGrid(const Bbox &all)
  {
    const double spanX = std::max(all.maxx - all.minx, 1.0);
    const double spanY = std::max(all.maxy - all.miny, 1.0);
    nx_ = std::max(1, static_cast<int>(std::ceil(std::sqrt(static_cast<double>(segs_.size())))));
    ny_ = nx_;
    minx_ = all.minx;
    miny_ = all.miny;
    cellW_ = spanX / static_cast<double>(nx_);
    cellH_ = spanY / static_cast<double>(ny_);
    cells_.resize(static_cast<std::size_t>(nx_) * static_cast<std::size_t>(ny_));
    marks_.assign(segs_.size(), 0);
    for (int i = 0; i < static_cast<int>(segs_.size()); ++i)
    {
      insert(i);
    }
  }

  [[nodiscard]] bool cellHits(int cx, int cy, const std::array<Point, 3> &t, Contact contact) const
  {
    const std::vector<int> &cell =
        cells_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(nx_) + static_cast<std::size_t>(cx)];
    for (const int si : cell)
    {
      if (marks_[static_cast<std::size_t>(si)] == stamp_)
      {
        continue;
      }
      marks_[static_cast<std::size_t>(si)] = stamp_;
      if (!separated(*segs_[static_cast<std::size_t>(si)], t, contact))
      {
        return true;
      }
    }
    return false;
  }

  [[nodiscard]] int cellX(long long x) const
  {
    return std::clamp(static_cast<int>((static_cast<double>(x) - minx_) / cellW_), 0, nx_ - 1);
  }

  [[nodiscard]] int cellY(long long y) const
  {
    return std::clamp(static_cast<int>((static_cast<double>(y) - miny_) / cellH_), 0, ny_ - 1);
  }

  void insert(int index)
  {
    const Segment &s = *segs_[static_cast<std::size_t>(index)];
    const int cx0 = cellX(std::min(s.a.x, s.b.x));
    const int cx1 = cellX(std::max(s.a.x, s.b.x));
    const int cy0 = cellY(std::min(s.a.y, s.b.y));
    const int cy1 = cellY(std::max(s.a.y, s.b.y));
    for (int cy = cy0; cy <= cy1; ++cy)
    {
      for (int cx = cx0; cx <= cx1; ++cx)
      {
        cells_[static_cast<std::size_t>(cy) * static_cast<std::size_t>(nx_) + static_cast<std::size_t>(cx)].push_back(
            index);
      }
    }
  }

  std::vector<const Segment *> segs_;
  std::vector<std::vector<int>> cells_;
  mutable std::vector<unsigned> marks_;
  mutable unsigned stamp_ = 0;
  double minx_ = 0.0;
  double miny_ = 0.0;
  double cellW_ = 1.0;
  double cellH_ = 1.0;
  int nx_ = 1;
  int ny_ = 1;
};

std::array<Point, 3> cornersOf(const TinField &tin, std::size_t face)
{
  const Triangle &t = tin.ct.mesh.triangles[face];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  return {v[static_cast<std::size_t>(t.a)], v[static_cast<std::size_t>(t.b)], v[static_cast<std::size_t>(t.c)]};
}

// A face that no land boundary enters (touches) lies wholly on one side of it, so one point inside tells the side.
std::vector<bool> faceMask(const TinField &tin, const SparseChart &chart, Contact contact)
{
  std::vector<bool> mask(tin.ct.mesh.triangles.size(), false);
  if (chart.land.empty())
  {
    return mask;
  }
  const LandQuery index(chart.land);
  const LandSegmentIndex segIndex(chart.land);
  for (std::size_t f = 0; f < mask.size(); ++f)
  {
    const std::array<Point, 3> pts = cornersOf(tin, f);
    mask[f] = segIndex.meets(pts, contact) || index.containsCentroid(pts);
  }
  return mask;
}

} // namespace

bool pointInLand(const std::vector<LandArea> &land, Point q)
{
  return pointInLand(land, static_cast<double>(q.x), static_cast<double>(q.y));
}

bool pointInLand(const std::vector<LandArea> &land, double x, double y)
{
  for (const LandArea &a : land)
  {
    if (insideArea(a, x, y))
    {
      return true;
    }
  }
  return false;
}

std::vector<bool> landFaceMask(const TinField &tin, const SparseChart &chart)
{
  LL_PROFILE_SCOPE("land_face_mask.build");
  return faceMask(tin, chart, Contact::Interior);
}

namespace
{

using GridKey = std::pair<std::int64_t, std::int64_t>;

std::set<GridKey> quayCorners(const SparseChart &chart)
{
  std::set<GridKey> out;
  for (const Wall &wall : chart.walls)
  {
    if (wall.type == WallType::Quay)
    {
      std::transform(wall.line.begin(), wall.line.end(), std::inserter(out, out.end()),
                     [](const Point &p) { return GridKey{p.x, p.y}; });
    }
  }
  return out;
}

// Land and depth areas, if they hold every sounding of the chart; else they do not tell where its data end.
std::vector<LandArea> chartedAreas(const SparseChart &chart)
{
  std::vector<LandArea> areas = chart.land;
  std::transform(chart.depare.begin(), chart.depare.end(), std::back_inserter(areas),
                 [](const DeparePolygon &d) { return LandArea{d.boundary}; });
  const LandQuery inside(areas);
  const bool complete = !chart.depare.empty() && !chart.soundings.empty() &&
                        std::all_of(chart.soundings.begin(), chart.soundings.end(), [&inside](const Sounding &s)
                                    { return s.role != SoundingRole::Cartographic || inside.covers(s.pos); });
  return complete ? areas : std::vector<LandArea>{};
}

using SideFaces = std::map<std::pair<int, int>, std::vector<std::size_t>>;

std::array<std::pair<int, int>, 3> sidesOf(const Triangle &t)
{
  return {std::minmax({t.a, t.b}), std::minmax({t.b, t.c}), std::minmax({t.c, t.a})};
}

// Of the faces listed by side, those with a side that no other face of the triangulation has.
std::vector<std::size_t> rimFaces(const std::vector<Triangle> &faces, const SideFaces &sides)
{
  std::map<std::pair<int, int>, int> uses;
  for (const Triangle &t : faces)
  {
    for (const auto &side : sidesOf(t))
    {
      ++uses[side];
    }
  }
  std::vector<std::size_t> out;
  for (const auto &[side, listed] : sides)
  {
    if (uses[side] == 1)
    {
      out.push_back(listed.front());
    }
  }
  return out;
}

SideFaces facesOutside(const TinField &tin, const std::vector<LandArea> &charted)
{
  const LandQuery inside(charted);
  SideFaces out;
  for (std::size_t f = 0; !charted.empty() && f < tin.ct.mesh.triangles.size(); ++f)
  {
    if (!inside.containsCentroid(cornersOf(tin, f)))
    {
      for (const auto &side : sidesOf(tin.ct.mesh.triangles[f]))
      {
        out[side].push_back(f);
      }
    }
  }
  return out;
}

// Faces outside the charted areas, reached from the rim of the triangulation. A gap inside the data stays water: there
// an area is missing, not the sea.
std::vector<bool> pastTheData(const TinField &tin, const SparseChart &chart)
{
  const std::vector<Triangle> &faces = tin.ct.mesh.triangles;
  const SideFaces outside = facesOutside(tin, chartedAreas(chart));
  std::vector<bool> past(faces.size(), false);
  std::vector<std::size_t> queue = rimFaces(faces, outside);
  while (!queue.empty())
  {
    const std::size_t f = queue.back();
    queue.pop_back();
    if (!past[f])
    {
      past[f] = true;
      for (const auto &side : sidesOf(faces[f]))
      {
        const std::vector<std::size_t> &next = outside.at(side);
        queue.insert(queue.end(), next.begin(), next.end());
      }
    }
  }
  return past;
}

} // namespace

std::vector<bool> quayVertices(const TinField &tin, const SparseChart &chart)
{
  const std::set<GridKey> quay = quayCorners(chart);
  std::vector<bool> out(tin.ct.mesh.vertices.size(), false);
  for (std::size_t i = 0; !quay.empty() && i < out.size(); ++i)
  {
    out[i] = quay.count({tin.ct.mesh.vertices[i].x, tin.ct.mesh.vertices[i].y}) != 0;
  }
  return out;
}

bool unknownQuaySide(const TinField &tin, const QuayPanel &panel)
{
  return tin.quayFeet[panel.a] == QuayFoot::Unknown || tin.quayFeet[panel.b] == QuayFoot::Unknown;
}

bool unknownQuayFace(const TinField &tin, int face)
{
  if (tin.quayFeet.empty())
    return false;
  const Triangle &t = tin.ct.mesh.triangles[face];
  const auto unknown = [&](int i)
  { return i < static_cast<int>(tin.quayFeet.size()) && tin.quayFeet[i] == QuayFoot::Unknown; };
  return unknown(t.a) || unknown(t.b) || unknown(t.c);
}

std::vector<bool> unsolvedFaceMask(const TinField &tin, const SparseChart &chart)
{
  std::vector<bool> mask = landFaceMask(tin, chart);
  if (!tin.quayFeet.empty())
  {
    for (int f = 0; f < static_cast<int>(mask.size()); ++f)
      mask[f] = mask[f] || unknownQuayFace(tin, f);
    return mask;
  }
  const std::vector<bool> quay = quayVertices(tin, chart);
  for (std::size_t f = 0; f < mask.size(); ++f)
  {
    const Triangle &t = tin.ct.mesh.triangles[f];
    mask[f] = mask[f] || quay[static_cast<std::size_t>(t.a)] || quay[static_cast<std::size_t>(t.b)] ||
              quay[static_cast<std::size_t>(t.c)];
  }
  return mask;
}

std::vector<bool> isobathFaceMask(const TinField &tin, const SparseChart &chart)
{
  std::vector<bool> mask = unsolvedFaceMask(tin, chart);
  const std::vector<bool> past = pastTheData(tin, chart);
  std::transform(mask.begin(), mask.end(), past.begin(), mask.begin(), std::logical_or<>());
  return mask;
}

std::vector<bool> shoreFaceMask(const TinField &tin, const SparseChart &chart)
{
  LL_PROFILE_SCOPE("shore_face_mask.build");
  return faceMask(tin, chart, Contact::Touch);
}

} // namespace leadline
