#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "point.h"
#include "quantizer.h"

namespace leadline::strip_detail
{

using GridKey = std::pair<std::int64_t, std::int64_t>;

// World-metre length of a grid displacement (per-axis Quantizer: grid units are not metres, 133).
inline double worldLen(const Quantizer &quant, double dxGrid, double dyGrid)
{
  return std::hypot(dxGrid / quant.scaleX(), dyGrid / quant.scaleY());
}

// Median world length of a segment list (world metres); 0.0 when empty.
inline double medianSegmentLenM(const std::vector<Segment> &segs, const Quantizer &quant)
{
  std::vector<double> len;
  for (const Segment &s : segs)
  {
    len.push_back(worldLen(quant, s.a.x - s.b.x, s.a.y - s.b.y));
  }
  if (len.empty())
  {
    return 0.0;
  }
  std::sort(len.begin(), len.end());
  return len[len.size() / 2];
}

// Median world length of contour links (non-wall constraints) — the chart's own vertex spacing scale.
inline double medianLinkM(const CdtInput &in, const Quantizer &quant)
{
  std::vector<Segment> segs;
  for (const ConstraintSegment &c : in.constraints)
  {
    if (c.wall)
    {
      continue;
    }
    const Point &a = in.nodes[static_cast<std::size_t>(c.u)];
    const Point &b = in.nodes[static_cast<std::size_t>(c.v)];
    segs.push_back(Segment{a, b});
  }
  return medianSegmentLenM(segs, quant);
}

// Bucket key for world-metre spatial hash grids (deterministic std::map ordering).
inline GridKey worldCellKey(const Quantizer &quant, const Point &p, double cellM)
{
  const double wx = static_cast<double>(p.x) / quant.scaleX();
  const double wy = static_cast<double>(p.y) / quant.scaleY();
  return {static_cast<std::int64_t>(std::floor(wx / cellM)), static_cast<std::int64_t>(std::floor(wy / cellM))};
}

// Exact integer-grid coordinate set of existing mesh nodes for Steiner dedup.
inline std::set<GridKey> nodeKeySet(const std::vector<Point> &nodes)
{
  std::set<GridKey> taken;
  for (const Point &v : nodes)
  {
    taken.insert({v.x, v.y});
  }
  return taken;
}

// Exact ladder rung index, or -1 when depth is not a ladder rung.
inline int findLevelIndex(const std::vector<double> &levels, double depth)
{
  for (std::size_t i = 0; i < levels.size(); ++i)
  {
    if (levels[i] == depth)
    {
      return static_cast<int>(i);
    }
  }
  return -1;
}

// Cartographic sounding with its charted depth (grid position + metres). index = position in the
// source chart's soundings vector (-1 = not tracked).
struct SoundingEntry
{
  Point pos;
  double depth = 0.0;
  int index = -1;
};

// Bucket grid over cartographic soundings for bounded nearest / collect queries (world metres;
// map-keyed, so an answer never depends on iteration order; ring scans run in fixed dx/dy order).
// Ignores NeatlineSupport scaffolding (095). Shared by strip_relax (tether weight) and
// strip_refine (sounding guard / residual prior, #150).
class SoundingGrid
{
public:
  SoundingGrid(const std::vector<Sounding> &soundings, const Quantizer &quant, double cellM)
      : quant_(quant), cell_(cellM > 0.0 ? cellM : 1.0)
  {
    int next = 0;
    for (const Sounding &s : soundings)
    {
      const int index = next++;
      if (s.role != SoundingRole::Cartographic)
      {
        continue;
      }
      cells_[worldCellKey(quant_, s.pos, cell_)].push_back(SoundingEntry{s.pos, s.depth, index});
    }
  }

  [[nodiscard]] bool empty() const { return cells_.empty(); }

  // Nearest sounding distance within capM; infinity when none lives within the cap.
  [[nodiscard]] double nearestWithinM(const Point &p, double capM) const
  {
    double best = std::numeric_limits<double>::infinity();
    forEachWithin(p, capM, [&best, &p, this](const SoundingEntry &e)
                  { best = std::min(best, worldLen(quant_, p.x - e.pos.x, p.y - e.pos.y)); });
    return best;
  }

  // All soundings within capM, deterministic order (ring scan, fixed dx/dy, insertion order in cell).
  void collectWithin(const Point &p, double capM, std::vector<SoundingEntry> &out) const
  {
    forEachWithin(p, capM, [&out](const SoundingEntry &e) { out.push_back(e); });
  }

private:
  using Key = GridKey;

  // Ring scan around p's cell in fixed dx/dy order, visiting every sounding within capM (world m).
  template <typename F> void forEachWithin(const Point &p, double capM, F &&visit) const
  {
    const Key base = worldCellKey(quant_, p, cell_);
    const std::int64_t r = static_cast<std::int64_t>(std::ceil(capM / cell_));
    for (std::int64_t dy = -r; dy <= r; ++dy)
    {
      for (std::int64_t dx = -r; dx <= r; ++dx)
      {
        const auto it = cells_.find({base.first + dx, base.second + dy});
        if (it == cells_.end())
        {
          continue;
        }
        for (const SoundingEntry &e : it->second)
        {
          if (worldLen(quant_, p.x - e.pos.x, p.y - e.pos.y) <= capM)
          {
            visit(e);
          }
        }
      }
    }
  }
  const Quantizer &quant_;
  double cell_;
  std::map<Key, std::vector<SoundingEntry>> cells_;
};

// Nearest OTHER point distance (world metres) — helper of medianSoundingSpacingM.
inline double nearestOtherM(const std::vector<Point> &pts, std::size_t i, const Quantizer &quant)
{
  double best = std::numeric_limits<double>::infinity();
  for (std::size_t j = 0; j < pts.size(); ++j)
  {
    if (i != j)
    {
      best = std::min(best, worldLen(quant, pts[i].x - pts[j].x, pts[i].y - pts[j].y));
    }
  }
  return best;
}

// Median nearest-neighbour distance between cartographic soundings (world metres); 0 when < 2.
// Deterministic stride keeps worst-case cost bounded on dense ENC SOUNDG clouds.
inline double medianSoundingSpacingM(const std::vector<Sounding> &soundings, const Quantizer &quant)
{
  std::vector<Point> pts;
  for (const Sounding &snd : soundings)
  {
    if (snd.role == SoundingRole::Cartographic)
    {
      pts.push_back(snd.pos);
    }
  }
  if (pts.size() < 2)
  {
    return 0.0;
  }
  const std::size_t step = std::max<std::size_t>(1, pts.size() / 256);
  std::vector<double> nn;
  for (std::size_t i = 0; i < pts.size(); i += step)
  {
    nn.push_back(nearestOtherM(pts, i, quant));
  }
  std::sort(nn.begin(), nn.end());
  return nn[nn.size() / 2];
}

} // namespace leadline::strip_detail
