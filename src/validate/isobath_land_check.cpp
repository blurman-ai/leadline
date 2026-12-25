#include "validate/isobath_land_check.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <utility>

#include "geomorph/segment_index.h"
#include "land_mask.h"
#include "predicates.h"

namespace leadline
{

namespace
{

// Crossings are doubles on a grid of at most 2^29: 20 binary places keep them to 5e-7 of a grid unit, and every
// product of the signs fits 128 bits.
constexpr double kScale = 1048576.0;
// The ends of an isobath on the shore are rounded; this is well above that and far below any width of land.
constexpr double kRounding = 1e-6;

Point scaled(double x, double y) { return {std::llround(x * kScale), std::llround(y * kScale)}; }

Point scaled(const Point &p) { return scaled(static_cast<double>(p.x), static_cast<double>(p.y)); }

// Where the shore c->d cuts a->b, as shares of a->b. Whether it does is exact, only the place is rounded.
void addCuts(Point a, Point b, const std::pair<Point, Point> &shore, std::vector<double> &cuts)
{
  const auto &[c, d] = shore;
  const double dx = static_cast<double>(b.x - a.x);
  const double dy = static_cast<double>(b.y - a.y);
  const int sideC = orient2d(a, b, c);
  const int sideD = orient2d(a, b, d);
  if (sideC * sideD < 0 && orient2d(c, d, a) * orient2d(c, d, b) <= 0)
  {
    const double ex = static_cast<double>(d.x - c.x);
    const double ey = static_cast<double>(d.y - c.y);
    const double t = (static_cast<double>(c.x - a.x) * ey - static_cast<double>(c.y - a.y) * ex) / (dx * ey - dy * ex);
    cuts.push_back(std::clamp(t, 0.0, 1.0));
  }
  for (const auto &[side, p] : {std::pair{sideC, c}, std::pair{sideD, d}})
  {
    if (side == 0) // an end of the shore on the line of the segment
    {
      const double t =
          (static_cast<double>(p.x - a.x) * dx + static_cast<double>(p.y - a.y) * dy) / (dx * dx + dy * dy);
      cuts.push_back(std::clamp(t, 0.0, 1.0));
    }
  }
}

class LandCheck
{
public:
  explicit LandCheck(const std::vector<LandArea> &land) : inside_(land)
  {
    for (const LandArea &area : land)
    {
      std::transform(area.boundary.begin(), area.boundary.end(), std::back_inserter(shore_),
                     [](const Segment &s) { return std::pair{scaled(s.a), scaled(s.b)}; });
    }
    index_.build(shore_);
  }

  // The shore cuts the segment into parts; each lies on one side, so its middle tells the side.
  [[nodiscard]] bool onLand(const IsoSeg &s) const
  {
    const std::vector<double> cuts = cutsOf(scaled(s.ax, s.ay), scaled(s.bx, s.by));
    for (std::size_t i = 0; i + 1 < cuts.size(); ++i)
    {
      const double t = 0.5 * (cuts[i] + cuts[i + 1]);
      if (deepInside(s.ax + t * (s.bx - s.ax), s.ay + t * (s.by - s.ay)))
      {
        return true;
      }
    }
    return false;
  }

private:
  [[nodiscard]] std::vector<double> cutsOf(Point a, Point b) const
  {
    std::vector<double> cuts = {0.0, 1.0};
    const auto cut = [&](std::size_t i)
    {
      addCuts(a, b, shore_[i], cuts);
      return false; // go on to the next one
    };
    if (a != b)
    {
      static_cast<void>(index_.anyAlong(a, b, cut));
    }
    std::sort(cuts.begin(), cuts.end());
    return cuts;
  }

  [[nodiscard]] bool deepInside(double x, double y) const
  {
    std::array<double, 2> shore{};
    return inside_.contains(x, y) && index_.nearest({x * kScale, y * kScale}, shore) &&
           std::hypot(shore[0] - x * kScale, shore[1] - y * kScale) > kRounding * kScale;
  }

  LandQuery inside_;
  std::vector<std::pair<Point, Point>> shore_;
  SegmentIndex index_;
};

} // namespace

long isobathSegmentsOnLand(const std::vector<LandArea> &land, const std::vector<IsoLevel> &isos)
{
  if (land.empty())
  {
    return 0;
  }
  const LandCheck check(land);
  long out = 0;
  for (const IsoLevel &level : isos)
  {
    if (level.level > 0.0)
    {
      out += static_cast<long>(
          std::count_if(level.segs.begin(), level.segs.end(), [&check](const IsoSeg &s) { return check.onLand(s); }));
    }
  }
  return out;
}

} // namespace leadline
