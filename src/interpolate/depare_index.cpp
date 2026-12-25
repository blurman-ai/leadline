#include "interpolate/depare_index.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace leadline
{

namespace
{

// World-frame y of a grid point.
double worldY(const Quantizer &quant, std::int64_t y) { return static_cast<double>(y) / quant.scaleY(); }

} // namespace

bool DepareIndex::crossesRight(const SegY &s, double py, double px)
{
  if ((s.ay > py) == (s.by > py))
  {
    return false;
  }
  const double xc = s.ax + (py - s.ay) * (s.bx - s.ax) / (s.by - s.ay);
  return xc > px;
}

std::optional<std::size_t> DepareIndex::mostSpecific(const std::vector<int> &crossings) const
{
  std::optional<std::size_t> best;
  double bestSpan = std::numeric_limits<double>::infinity();
  for (std::size_t area = 0; area < areas_.size(); ++area)
  {
    if ((crossings[area] & 1) == 0)
    {
      continue;
    }
    const DepareRange &r = areas_[area];
    const double span = r.zmax - r.zmin;
    if (span < bestSpan || (span == bestSpan && best.has_value() && r.zmin < areas_[*best].zmin))
    {
      bestSpan = span;
      best = area;
    }
  }
  return best;
}

DepareIndex::SegY DepareIndex::makeSegY(const Segment &s, std::size_t area) const
{
  SegY seg;
  seg.ax = static_cast<double>(s.a.x) / quant_.scaleX();
  seg.ay = worldY(quant_, s.a.y);
  seg.bx = static_cast<double>(s.b.x) / quant_.scaleX();
  seg.by = worldY(quant_, s.b.y);
  seg.area = area;
  return seg;
}

void DepareIndex::addArea(const DeparePolygon &d, std::size_t area, double &yMin, double &yMax)
{
  areas_.push_back(DepareRange{d.zmin, d.zmax});
  for (const Segment &s : d.boundary)
  {
    const SegY seg = makeSegY(s, area);
    yMin = std::min(yMin, std::min(seg.ay, seg.by));
    yMax = std::max(yMax, std::max(seg.ay, seg.by));
    pending_.push_back(seg);
  }
}

void DepareIndex::buildBands()
{
  yMin_ = std::floor(yMinPending_ / cell_) * cell_;
  const std::size_t bandCount = static_cast<std::size_t>(
      std::max<std::int64_t>(1, static_cast<std::int64_t>(std::ceil((yMaxPending_ - yMin_) / cell_)) + 1));
  bands_.assign(bandCount, {});
  for (const SegY &seg : pending_)
  {
    const double y0 = std::min(seg.ay, seg.by);
    const double y1 = std::max(seg.ay, seg.by);
    const std::size_t b0 = static_cast<std::size_t>(
        std::max<std::int64_t>(0, static_cast<std::int64_t>(std::floor((y0 - yMin_) / cell_))));
    const std::size_t b1 = static_cast<std::size_t>(std::min<std::int64_t>(
        static_cast<std::int64_t>(bands_.size()) - 1, static_cast<std::int64_t>(std::floor((y1 - yMin_) / cell_))));
    for (std::size_t b = b0; b <= b1; ++b)
    {
      bands_[b].push_back(seg);
    }
  }
  pending_.clear();
}

DepareIndex::DepareIndex(const std::vector<DeparePolygon> &depare, const Quantizer &quant, double cellM)
    : quant_(quant), cell_(cellM > 0.0 ? cellM : 100.0)
{
  if (depare.empty())
  {
    return;
  }
  areas_.reserve(depare.size());
  double yMin = std::numeric_limits<double>::infinity();
  double yMax = -std::numeric_limits<double>::infinity();
  for (std::size_t area = 0; area < depare.size(); ++area)
  {
    addArea(depare[area], area, yMin, yMax);
  }
  bounds_ = areas_;
  yMinPending_ = yMin;
  yMaxPending_ = yMax;
  buildBands();
}

std::optional<std::size_t> DepareIndex::areaAt(const Point &p) const
{
  if (areas_.empty())
  {
    return std::nullopt;
  }
  const double py = worldY(quant_, p.y);
  const double px = static_cast<double>(p.x) / quant_.scaleX();
  const std::int64_t bandRaw = static_cast<std::int64_t>(std::floor((py - yMin_) / cell_));
  if (bandRaw < 0 || bandRaw >= static_cast<std::int64_t>(bands_.size()))
  {
    return std::nullopt;
  }
  // Crossing parity per area over the one y-band (fixed in-band order — deterministic).
  std::vector<int> crossings(areas_.size(), 0);
  for (const SegY &s : bands_[static_cast<std::size_t>(bandRaw)])
  {
    if (crossesRight(s, py, px))
    {
      crossings[s.area] += 1;
    }
  }
  return mostSpecific(crossings);
}

std::optional<DepareRange> DepareIndex::containing(const Point &p) const
{
  const std::optional<std::size_t> area = areaAt(p);
  return area.has_value() ? std::optional<DepareRange>(bounds_[*area]) : std::nullopt;
}

void DepareIndex::openBrokenBounds(const std::vector<Sounding> &soundings)
{
  for (const Sounding &s : soundings)
  {
    const std::optional<std::size_t> area = s.role == SoundingRole::Cartographic ? areaAt(s.pos) : std::nullopt;
    if (area.has_value() && s.depth > areas_[*area].zmax)
    {
      bounds_[*area].zmax = std::numeric_limits<double>::infinity();
    }
    if (area.has_value() && s.depth < areas_[*area].zmin)
    {
      bounds_[*area].zmin = -std::numeric_limits<double>::infinity();
    }
  }
}

} // namespace leadline
