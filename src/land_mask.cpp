#include "land_mask.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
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

bool LandQuery::contains(double x, double y) const
{
  LL_PROFILE_SCOPE("land_query.contains");
  for (std::size_t i = 0; i < land_->size(); ++i)
  {
    if (!inBbox(boxes_[i], x, y))
    {
      continue;
    }
    const YSlabs &ys = slabs_[i];
    const bool hit =
        ys.slabs.empty()
            ? insideArea((*land_)[i], x, y)
            : boundaryContainsPoint(
                  ys.slabs[static_cast<std::size_t>(slabOf(y, ys.miny, ys.slabH, static_cast<int>(ys.slabs.size())))],
                  x, y);
    if (hit)
    {
      return true;
    }
  }
  return false;
}

bool LandQuery::contains(Point q) const { return contains(static_cast<double>(q.x), static_cast<double>(q.y)); }

namespace
{

// Triangle vertices are CCW (cdt invariant), so all three exact orientations are >= 0 inside.
bool pointInTriangle(const Point &a, const Point &b, const Point &c, const Point &p)
{
  return orient2d(a, b, p) >= 0 && orient2d(b, c, p) >= 0 && orient2d(c, a, p) >= 0;
}

bool onSegment(const Point &a, const Point &b, const Point &p)
{
  return orient2d(a, b, p) == 0 && std::min(a.x, b.x) <= p.x && p.x <= std::max(a.x, b.x) &&
         std::min(a.y, b.y) <= p.y && p.y <= std::max(a.y, b.y);
}

bool straddles(int oa, int ob) { return (oa > 0 && ob < 0) || (oa < 0 && ob > 0); }

bool touchesEndpoint(int o, const Point &a, const Point &b, const Point &p) { return o == 0 && onSegment(a, b, p); }

// Closed segment intersection (touch and collinear overlap count): masking a face that only grazes
// the coastline is what keeps extracted isobath endpoints from landing exactly on a land edge.
bool segmentsIntersect(const Point &a, const Point &b, const Point &c, const Point &d)
{
  const int o1 = orient2d(a, b, c);
  const int o2 = orient2d(a, b, d);
  const int o3 = orient2d(c, d, a);
  const int o4 = orient2d(c, d, b);
  if (straddles(o1, o2) && straddles(o3, o4))
  {
    return true;
  }
  return touchesEndpoint(o1, a, b, c) || touchesEndpoint(o2, a, b, d) || touchesEndpoint(o3, c, d, a) ||
         touchesEndpoint(o4, c, d, b);
}

bool segmentHitsTriangle(const Segment &s, const Point &a, const Point &b, const Point &c)
{
  if (pointInTriangle(a, b, c, s.a) || pointInTriangle(a, b, c, s.b))
  {
    return true;
  }
  return segmentsIntersect(s.a, s.b, a, b) || segmentsIntersect(s.a, s.b, b, c) || segmentsIntersect(s.a, s.b, c, a);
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

  [[nodiscard]] bool overlapsTriangle(const Point &a, const Point &b, const Point &c) const
  {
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
        if (cellHits(cx, cy, a, b, c))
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

  [[nodiscard]] bool cellHits(int cx, int cy, const Point &a, const Point &b, const Point &c) const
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
      if (segmentHitsTriangle(*segs_[static_cast<std::size_t>(si)], a, b, c))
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

bool faceOnLand(const LandQuery &index, const LandSegmentIndex &segIndex, const TinField &tin, int face)
{
  const Triangle &t = tin.ct.mesh.triangles[static_cast<std::size_t>(face)];
  const std::vector<Point> &v = tin.ct.mesh.vertices;
  const Point a = v[static_cast<std::size_t>(t.a)];
  const Point b = v[static_cast<std::size_t>(t.b)];
  const Point c = v[static_cast<std::size_t>(t.c)];
  const std::array<Point, 3> pts = {a, b, c};
  for (const Point &p : pts)
  {
    if (index.contains(static_cast<double>(p.x), static_cast<double>(p.y)))
    {
      return true;
    }
  }
  const std::array<std::array<double, 2>, 4> mids = {{{0.5 * (a.x + b.x), 0.5 * (a.y + b.y)},
                                                      {0.5 * (b.x + c.x), 0.5 * (b.y + c.y)},
                                                      {0.5 * (c.x + a.x), 0.5 * (c.y + a.y)},
                                                      {(a.x + b.x + c.x) / 3.0, (a.y + b.y + c.y) / 3.0}}};
  for (const std::array<double, 2> &m : mids)
  {
    if (index.contains(m[0], m[1]))
    {
      return true;
    }
  }
  return segIndex.overlapsTriangle(a, b, c);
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
  std::vector<bool> mask(tin.ct.mesh.triangles.size(), false);
  if (chart.land.empty())
  {
    return mask;
  }
  const LandQuery index(chart.land);
  const LandSegmentIndex segIndex(chart.land);
  for (int f = 0; f < static_cast<int>(mask.size()); ++f)
  {
    mask[static_cast<std::size_t>(f)] = faceOnLand(index, segIndex, tin, f);
  }
  return mask;
}

} // namespace leadline
