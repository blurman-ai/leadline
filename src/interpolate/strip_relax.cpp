#include "interpolate/strip_relax.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <utility>

#include "chart_ops.h"
#include "chart_quantizer.h"
#include "dcel_ops.h"
#include "geomorph/contour_correspondence.h"
#include "interpolate/depare_index.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/source_spacing.h"
#include "interpolate/strip_common.h"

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
  const std::vector<DepareRange> *depareRanges = nullptr;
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
    if (v < ctx.depareRanges->size() && (*ctx.depareRanges)[v].zmax >= (*ctx.depareRanges)[v].zmin)
    {
      const DepareRange &dz = (*ctx.depareRanges)[v];
      zNext[v] = std::clamp(zNext[v], std::max(b.l1, dz.zmin), std::min(b.l2, dz.zmax));
    }
  }
}

// Per-vertex relaxation plan: pin flag, chart bracket, sounding-distance tether weight.
struct RelaxPlan
{
  std::vector<bool> pinned;
  std::vector<RelaxBracket> brackets;
  std::vector<double> alpha;       // 1.0 = keep the #146 prior untouched
  std::vector<DepareRange> depare; // tightened clamp per vertex (zmin > zmax = none/disjoint)
};

struct PlanCtx
{
  const TinField *tin = nullptr;
  const LevelLines *ll = nullptr;
  const strip_detail::SoundingGrid *soundings = nullptr;
  const StripRelaxParams *params = nullptr;
  double rangeM = 0.0;
  int originalCount = 0;
  StripRelaxStats *stats = nullptr;
  RelaxPlan *plan = nullptr;
  const DepareIndex *depare = nullptr;
};

// Intersect the vertex's strip bracket with its containing DEPARE area; a DISJOINT area is
// contradictory chart data — the strip bracket stays authoritative (counted, not applied).
void planDepareBracket(std::size_t v, PlanCtx &c)
{
  const std::optional<DepareRange> hit = c.depare->containing(c.tin->ct.mesh.vertices[v]);
  if (!hit.has_value())
  {
    return;
  }
  const RelaxBracket &b = c.plan->brackets[v];
  if (hit->zmin <= b.l2 && hit->zmax >= b.l1)
  {
    c.plan->depare[v] = DepareRange{std::max(b.l1, hit->zmin), std::min(b.l2, hit->zmax)};
    ++c.stats->depareClamped;
  }
  else
  {
    ++c.stats->depareDisjoint;
  }
}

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
  if (c.depare != nullptr)
  {
    planDepareBracket(v, c);
  }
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
  plan.depare.assign(n, DepareRange{1.0, 0.0}); // zmin > zmax = no DEPARE tightening here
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
  const Quantizer quant = quantizerFromChart(chart);
  const double linkM = medianLinkM(scaleInput(chart, in), quant);
  const double sndSpacingM = strip_detail::medianSoundingSpacingM(chart.soundings, quant);
  const double rangeM = resolveRangeM(params, linkM, sndSpacingM);
  const strip_detail::SoundingGrid soundings(chart.soundings, quant, std::max(rangeM, 1.0));
  RelaxPlan plan = initPlan(n, originalCount);
  stats.pinned = originalCount;
  const LevelLines ll = buildLevelLines(chart);
  std::optional<DepareIndex> depare;
  if (params.depareClamp)
  {
    depare.emplace(filterRedundantDepare(chart), quant, 100.0);
  }
  PlanCtx ctx{&tin,    &ll,    &soundings,
              &params, rangeM, originalCount,
              &stats,  &plan,  depare.has_value() ? &depare.value() : nullptr};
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
  const Quantizer quant = quantizerFromChart(chart);
  RelaxPlan plan = preparePlan(tin, in, chart, params, res.stats);
  std::vector<std::vector<RingNeighbor>> ring = buildRing(dcel, tin.depth, quant, params.barrierLand);
  SweepCtx sweep{&ring, &tin.depth, &plan.alpha, &plan.brackets, &plan.pinned, &plan.depare};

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
