#include "interpolate/strip_relax.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>

#include "dcel.h"
#include "geomorph/contour_correspondence.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/strip_common.h"
#include "quantizer.h"

namespace leadline
{

namespace
{

using Key = strip_detail::GridKey;
using strip_detail::medianLinkM;
using strip_detail::worldCellKey;
using strip_detail::worldLen;

constexpr double kSoundingRangeLinkFactor =
    0.65; // curvy plateau 90-120 m at link 153 m: sounding-local pull, prior preserved outside
constexpr double kSoundingRangeSpacingFactor = 0.5;
constexpr double kSoundingRangeLinkCap = 6.0;

// Bucket grid over cartographic soundings for bounded nearest-sounding queries (world metres;
// map-keyed, so the answer never depends on iteration order). Ignores NeatlineSupport scaffolding
// (095). Only distances up to a cap matter: alpha saturates at the cap, so the scan stays local.
class SoundingGrid
{
public:
  SoundingGrid(const std::vector<Sounding> &soundings, const Quantizer &quant, double cellM)
      : quant_(quant), cell_(cellM > 0.0 ? cellM : 1.0)
  {
    for (const Sounding &s : soundings)
    {
      if (s.role != SoundingRole::Cartographic)
      {
        continue;
      }
      cells_[worldCellKey(quant_, s.pos, cell_)].push_back(s.pos);
    }
  }

  [[nodiscard]] bool empty() const { return cells_.empty(); }

  // Nearest sounding distance within capM; infinity when none lives within the cap.
  [[nodiscard]] double nearestWithinM(const Point &p, double capM) const
  {
    double best = std::numeric_limits<double>::infinity();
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
        for (const Point &q : it->second)
        {
          best = std::min(best, worldLen(quant_, p.x - q.x, p.y - q.y));
        }
      }
    }
    return best;
  }

private:
  const Quantizer &quant_;
  double cell_;
  std::map<Key, std::vector<Point>> cells_;
};

// 1-ring neighbour with its inverse-distance weight (nearer neighbours count more; measured: an
// inverse-square law collapses the ring average onto the nearest contour corner and both weakens
// the sounding pull and regresses the curvy bench vs plain 1/d).
struct RingNeighbor
{
  int v = -1;
  double weight = 0.0;
};

// Land = elevation above datum (negative depth); a water<->land edge is never blended through, same
// class of barrier as a wall (054/§59; measured leak #130). Excluded at graph build time, so no
// relaxation step can even read across the coastline.
bool isBarrierEdge(const HalfEdge &he, double zFrom, double zTo, bool barrierLand)
{
  if (he.wall)
  {
    return true;
  }
  return barrierLand && ((zFrom < 0.0) != (zTo < 0.0));
}

// Sort each ring by the neighbour's COORDINATE (not index) so the Jacobi accumulation order — and
// hence the bitwise converged field — is invariant under any relabelling of the vertices.
void sortRingByCoord(std::vector<std::vector<RingNeighbor>> &ring, const std::vector<Point> &vp)
{
  for (std::size_t v = 0; v < ring.size(); ++v)
  {
    std::sort(ring[v].begin(), ring[v].end(),
              [&vp](const RingNeighbor &a, const RingNeighbor &b)
              {
                const Point &pa = vp[static_cast<std::size_t>(a.v)];
                const Point &pb = vp[static_cast<std::size_t>(b.v)];
                return pa.x != pb.x ? pa.x < pb.x : pa.y < pb.y;
              });
  }
}

// Barrier-guarded 1-ring with inverse-distance weights in world metres, built once per relaxation.
std::vector<std::vector<RingNeighbor>> buildRing(const Dcel &dcel, const std::vector<double> &depth,
                                                 const Quantizer &quant, bool barrierLand)
{
  std::vector<std::vector<RingNeighbor>> ring(depth.size());
  const std::vector<Point> &vp = dcel.vertices;
  for (std::size_t he = 0; he < dcel.halfEdges.size(); ++he)
  {
    const HalfEdge &e = dcel.halfEdges[he];
    const int to = halfEdgeDest(dcel, static_cast<int>(he));
    if (isBarrierEdge(e, depth[static_cast<std::size_t>(e.origin)], depth[static_cast<std::size_t>(to)], barrierLand))
    {
      continue;
    }
    const double dx =
        static_cast<double>(vp[static_cast<std::size_t>(e.origin)].x - vp[static_cast<std::size_t>(to)].x);
    const double dy =
        static_cast<double>(vp[static_cast<std::size_t>(e.origin)].y - vp[static_cast<std::size_t>(to)].y);
    const double d = std::max(worldLen(quant, dx, dy), 1e-6);
    ring[static_cast<std::size_t>(e.origin)].push_back(RingNeighbor{to, 1.0 / d});
  }
  sortRingByCoord(ring, vp);
  return ring;
}

// Chart bracket [L1, L2] of an Inserted vertex: the ladder pair its #146 prior sits in. ok=false when
// the prior is off the ladder (honest "mark, don't fabricate" — such a vertex stays at its prior).
struct RelaxBracket
{
  bool ok = false;
  double l1 = 0.0;
  double l2 = 0.0;
};

RelaxBracket priorBracket(const LevelLines &ll, const Point &p, double prior)
{
  RelaxBracket out;
  const HormannSample s = hormannAtDepth(ll, {static_cast<double>(p.x), static_cast<double>(p.y)}, prior);
  if (s.ok)
  {
    out.ok = true;
    out.l1 = s.l1;
    out.l2 = s.l2;
  }
  return out;
}

// Everything the sweeps read per vertex, bundled to keep signatures within budget.
struct SweepCtx
{
  const std::vector<std::vector<RingNeighbor>> *ring = nullptr;
  const std::vector<double> *prior = nullptr;
  const std::vector<double> *alpha = nullptr;
  const std::vector<RelaxBracket> *brackets = nullptr;
  const std::vector<bool> *pinned = nullptr;
};

// One synchronous Jacobi sweep in fixed vertex-index order: reads ONLY the previous buffer, writes the
// next — no sequential in-place drift, so the converged field is independent of processing order.
// alpha[v] is the per-vertex tether weight (decaying with sounding distance).
void relaxSweep(const SweepCtx &ctx, const std::vector<double> &z, std::vector<double> &zNext)
{
  const std::size_t n = z.size();
  for (std::size_t v = 0; v < n; ++v)
  {
    if ((*ctx.pinned)[v] || !(*ctx.brackets)[v].ok || (*ctx.ring)[v].empty())
    {
      zNext[v] = z[v];
      continue;
    }
    double acc = 0.0;
    double wsum = 0.0;
    for (const RingNeighbor &nb : (*ctx.ring)[v])
    {
      acc += nb.weight * z[static_cast<std::size_t>(nb.v)];
      wsum += nb.weight;
    }
    const RelaxBracket &b = (*ctx.brackets)[v];
    zNext[v] = (1.0 - (*ctx.alpha)[v]) * (acc / wsum) + (*ctx.alpha)[v] * (*ctx.prior)[v];
    zNext[v] = std::clamp(zNext[v], b.l1, b.l2);
  }
}

// Per-vertex relaxation plan: pin flag, chart bracket, sounding-distance tether weight.
struct RelaxPlan
{
  std::vector<bool> pinned;
  std::vector<RelaxBracket> brackets;
  std::vector<double> alpha; // 1.0 = keep the #146 prior untouched
};

struct PlanCtx
{
  const TinField *tin = nullptr;
  const LevelLines *ll = nullptr;
  const SoundingGrid *soundings = nullptr;
  const StripRelaxParams *params = nullptr;
  double rangeM = 0.0;
  int originalCount = 0;
  StripRelaxStats *stats = nullptr;
  RelaxPlan *plan = nullptr;
};

void planVertex(std::size_t v, PlanCtx &c)
{
  if (v < static_cast<std::size_t>(c.originalCount))
  {
    return; // Original: contour / sounding / wall — pinned forever (#115)
  }
  c.plan->brackets[v] = priorBracket(*c.ll, c.tin->ct.mesh.vertices[v], c.tin->depth[v]);
  if (!c.plan->brackets[v].ok)
  {
    ++c.stats->noBracket;
    return;
  }
  if (!c.soundings->empty())
  {
    const double d = c.soundings->nearestWithinM(c.tin->ct.mesh.vertices[v], c.rangeM);
    c.plan->alpha[v] = c.params->alphaNear + (1.0 - c.params->alphaNear) * std::min(1.0, d / c.rangeM);
  }
}

double nearestOtherM(const std::vector<Point> &pts, std::size_t i, const Quantizer &quant)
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
double medianSoundingSpacingM(const std::vector<Sounding> &soundings, const Quantizer &quant)
{
  std::vector<Point> pts;
  for (const Sounding &s : soundings)
  {
    if (s.role == SoundingRole::Cartographic)
    {
      pts.push_back(s.pos);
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

// Sounding reach in world metres: explicit override, else max(0.65 * linkM, 0.5 * medianSndSpacing),
// capped at 6 * linkM so sparse extrema-only charts don't stretch relaxation across unrelated strips.
double resolveRangeM(const StripRelaxParams &params, double linkM, double sndSpacingM)
{
  if (params.soundingRangeM > 0.0)
  {
    return params.soundingRangeM;
  }
  const double clampedLink = std::max(linkM, 1.0);
  const double base = kSoundingRangeLinkFactor * clampedLink;
  const double fromSnd = std::min(kSoundingRangeSpacingFactor * sndSpacingM, kSoundingRangeLinkCap * clampedLink);
  return std::max(base, fromSnd);
}

// Pin flags for the Original prefix, blank brackets, prior-keeping alpha.
RelaxPlan initPlan(std::size_t n, int originalCount)
{
  RelaxPlan plan;
  plan.pinned.assign(n, false);
  plan.brackets.assign(n, RelaxBracket{});
  plan.alpha.assign(n, 1.0);
  for (int i = 0; i < originalCount; ++i)
  {
    plan.pinned[static_cast<std::size_t>(i)] = true;
  }
  return plan;
}

// Pins, brackets and tether weights for every vertex; also the barrier-guarded 1-ring.
RelaxPlan preparePlan(const TinField &tin, const CdtInput &in, const SparseChart &chart, const StripRelaxParams &params,
                      StripRelaxStats &stats)
{
  const std::size_t n = tin.depth.size();
  const int originalCount = std::clamp(params.originalNodeCount, 0, static_cast<int>(n));
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  const double linkM = medianLinkM(in, quant);
  const double sndSpacingM = medianSoundingSpacingM(chart.soundings, quant);
  const double rangeM = resolveRangeM(params, linkM, sndSpacingM);
  const SoundingGrid soundings(chart.soundings, quant, std::max(rangeM, 1.0));
  RelaxPlan plan = initPlan(n, originalCount);
  stats.pinned = originalCount;
  const LevelLines ll = buildLevelLines(chart);
  PlanCtx ctx{&tin, &ll, &soundings, &params, rangeM, originalCount, &stats, &plan};
  for (std::size_t v = static_cast<std::size_t>(originalCount); v < n; ++v)
  {
    planVertex(v, ctx);
  }
  return plan;
}

// Elastic displacement bookkeeping after the sweeps (the clamp already guarantees the bracket).
void finalizeStats(const std::vector<double> &z, const TinField &tin, const RelaxPlan &plan, int originalCount,
                   StripRelaxStats &stats)
{
  for (std::size_t v = static_cast<std::size_t>(originalCount); v < z.size(); ++v)
  {
    if (!plan.brackets[v].ok)
    {
      continue;
    }
    const double shift = std::abs(z[v] - tin.depth[v]);
    stats.maxPriorShift = std::max(stats.maxPriorShift, shift);
    if (shift > 0.0)
    {
      ++stats.relaxed;
    }
    if (z[v] < plan.brackets[v].l1 || z[v] > plan.brackets[v].l2)
    {
      ++stats.bracketViolations; // post-clamp bookkeeping (target 0)
    }
  }
}

} // namespace

std::vector<VertexOrigin> vertexOrigins(int originalNodeCount, std::size_t total)
{
  std::vector<VertexOrigin> out(total, VertexOrigin::Inserted);
  const int n = std::min(originalNodeCount, static_cast<int>(total));
  for (int i = 0; i < n; ++i)
  {
    out[static_cast<std::size_t>(i)] = VertexOrigin::Original;
  }
  return out;
}

StripRelaxResult stripRelax(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                            const StripRelaxParams &params)
{
  StripRelaxResult res;
  const int originalCount = std::clamp(params.originalNodeCount, 0, static_cast<int>(tin.depth.size()));
  const Dcel dcel = buildDcel(tin.ct);
  const Quantizer quant(chart.scaleX, chart.scaleY, chart.originX, chart.originY);
  RelaxPlan plan = preparePlan(tin, in, chart, params, res.stats);
  std::vector<std::vector<RingNeighbor>> ring = buildRing(dcel, tin.depth, quant, params.barrierLand);
  SweepCtx sweep{&ring, &tin.depth, &plan.alpha, &plan.brackets, &plan.pinned};

  std::vector<double> z = tin.depth;
  std::vector<double> zNext(tin.depth.size(), 0.0);
  const int sweeps = std::max(0, params.iterations);
  for (int it = 0; it < sweeps; ++it)
  {
    relaxSweep(sweep, z, zNext);
    z.swap(zNext);
  }
  res.stats.iterations = sweeps;
  finalizeStats(z, tin, plan, originalCount, res.stats);

  res.input = in;
  res.input.depth = z;
  res.tin = tin;
  res.tin.depth = z;
  return res;
}

} // namespace leadline
