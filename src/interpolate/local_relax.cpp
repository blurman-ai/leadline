#include "interpolate/local_relax.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include "profile/profiler.h"

namespace leadline
{

namespace
{

// One free vertex the sweeps update: its identity and the stencil read from the previous buffer.
struct Stencil
{
  int v = -1;
  std::vector<VertexNeighbour> ring;
};

// Everything one sweep reads, bundled to keep the sweep signature small.
struct SweepCtx
{
  const std::vector<Stencil> *stencils = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  LocalRelaxStats *stats = nullptr;
};

// One synchronous sweep in fixed vertex order: reads ONLY the previous buffer, so the settled field is
// independent of slot layout and relabelling.
void sweepOnce(const SweepCtx &ctx, const std::vector<double> &z, std::vector<double> &next)
{
  for (const Stencil &s : *ctx.stencils)
  {
    double acc = 0.0;
    double wsum = 0.0;
    for (const VertexNeighbour &nb : s.ring)
    {
      acc += nb.weight * z[static_cast<std::size_t>(nb.v)];
      wsum += nb.weight;
    }
    const NodeBracket &b = (*ctx.brackets)[static_cast<std::size_t>(s.v)];
    const double averaged = acc / wsum;
    if (averaged < b.lo || averaged > b.hi)
    {
      next[static_cast<std::size_t>(s.v)] = std::clamp(averaged, b.lo, b.hi);
      ++ctx.stats->clamped;
      continue;
    }
    next[static_cast<std::size_t>(s.v)] = averaged;
  }
}

// The unknowns of one call: free ball vertices with an honest bracket and a non-empty stencil. A free
// vertex without a bracket holds its proposal height and is counted, never silently relaxed.
std::vector<Stencil> buildStencils(const LiveCdt &mesh, const std::vector<int> &ball,
                                   const std::vector<NodeBracket> &brackets, int originalNodeCount,
                                   LocalRelaxStats &stats)
{
  std::vector<Stencil> stencils;
  for (const int v : ball)
  {
    const std::size_t idx = static_cast<std::size_t>(v);
    if (v < originalNodeCount)
    {
      continue; // original chart vertex: pinned forever
    }
    if (idx >= brackets.size() || !brackets[idx].ok)
    {
      ++stats.noBracket;
      continue;
    }
    std::vector<VertexNeighbour> ring = mesh.vertexNeighbours(v);
    if (!ring.empty())
    {
      stencils.push_back(Stencil{v, std::move(ring)});
    }
  }
  return stencils;
}

void writeBack(LiveCdt &mesh, const std::vector<Stencil> &stencils, const std::vector<double> &z,
               LocalRelaxStats &stats)
{
  for (const Stencil &s : stencils)
  {
    ++stats.relaxedNodes;
    const double before = mesh.depth(s.v);
    const double settled = z[static_cast<std::size_t>(s.v)];
    if (settled == before || !mesh.setDepth(s.v, settled))
    {
      continue;
    }
    ++stats.written;
    stats.maxShiftM = std::max(stats.maxShiftM, std::abs(settled - before));
  }
}

// The sweeps: full-length depth buffers, so a stencil never has to distinguish "updated" from "held" — a
// vertex outside the unknowns simply stays at its current depth (the Dirichlet boundary of the problem).
void runSweeps(LiveCdt &mesh, const std::vector<Stencil> &stencils, const std::vector<NodeBracket> &brackets,
               int sweeps, LocalRelaxStats &stats)
{
  std::vector<double> z(static_cast<std::size_t>(mesh.vertexCount()));
  for (std::size_t v = 0; v < z.size(); ++v)
  {
    z[v] = mesh.depth(static_cast<int>(v));
  }
  SweepCtx ctx{&stencils, &brackets, &stats};
  std::vector<double> next = z;
  for (int it = 0; it < sweeps; ++it)
  {
    next = z;
    sweepOnce(ctx, z, next);
    z.swap(next);
  }
  writeBack(mesh, stencils, z, stats);
}

} // namespace

LocalRelaxer::LocalRelaxer(LiveCdt &mesh, const Quantizer &quant, const std::vector<NodeBracket> &brackets,
                           int originalNodeCount)
    : mesh_(&mesh), quant_(&quant), brackets_(&brackets), originalNodeCount_(originalNodeCount)
{
}

double LocalRelaxer::lengthM(const Point &a, const Point &b) const
{
  return std::hypot(static_cast<double>(a.x - b.x) / quant_->scaleX(),
                    static_cast<double>(a.y - b.y) / quant_->scaleY());
}

// The relaxation neighbourhood: every vertex reachable from the seed within the relaxation length. A mesh
// path may leave the metric ball and re-enter on a crumpled patch; the neighbourhood is then smaller
// than the metric ball, which only tightens the boundary condition.
std::vector<int> LocalRelaxer::collectBall(int seed, double radiusM) const
{
  LL_PROFILE_SCOPE("local_relax.collect_ball");
  if (radiusM <= 0.0 || seed < 0 || seed >= mesh_->vertexCount())
  {
    return {};
  }
  const Point centre = mesh_->vertex(seed);
  std::vector<char> seen(static_cast<std::size_t>(mesh_->vertexCount()), 0);
  seen[static_cast<std::size_t>(seed)] = 1;
  std::vector<int> ball{seed};
  for (std::size_t head = 0; head < ball.size(); ++head)
  {
    for (const VertexNeighbour &nb : mesh_->vertexNeighbours(ball[head]))
    {
      const std::size_t idx = static_cast<std::size_t>(nb.v);
      if (seen[idx] != 0 || lengthM(mesh_->vertex(nb.v), centre) > radiusM)
      {
        continue;
      }
      seen[idx] = 1;
      ball.push_back(nb.v);
    }
  }
  std::sort(ball.begin(), ball.end());
  return ball;
}

LocalRelaxStats LocalRelaxer::relax(int seed, const LocalRelaxParams &params)
{
  LL_PROFILE_SCOPE("local_relax.relax");
  LocalRelaxStats stats;
  if (params.sweeps <= 0)
  {
    return stats;
  }
  const std::vector<int> ball = collectBall(seed, params.radiusM);
  if (ball.empty())
  {
    return stats;
  }
  stats.calls = 1;
  stats.ballMax = static_cast<int>(ball.size());
  const std::vector<Stencil> stencils = buildStencils(*mesh_, ball, *brackets_, originalNodeCount_, stats);
  if (!stencils.empty())
  {
    runSweeps(*mesh_, stencils, *brackets_, params.sweeps, stats);
  }
  return stats;
}

} // namespace leadline
