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

// What one stencil build reads: the metric scales, the chart brackets, the chart prefix size and the
// counters. Bundled so the builder keeps a small signature.
struct StencilInputs
{
  LiveCdt *mesh = nullptr;
  const Quantizer *quant = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  int originalNodeCount = 0;
  LocalRelaxStats *stats = nullptr;
};

// Everything one sweep reads, bundled to keep the sweep signature small. `mask` (optional) restricts the
// updated vertices to a subset of `stencils` — the tension path carries halo stencils it must not write.
struct SweepCtx
{
  const std::vector<Stencil> *stencils = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  LocalRelaxStats *stats = nullptr;
  const std::vector<char> *mask = nullptr;
};

// One synchronous sweep in fixed vertex order: reads ONLY the previous buffer, so the settled field is
// independent of slot layout and relabelling.
void sweepOnce(const SweepCtx &ctx, const std::vector<double> &z, std::vector<double> &next)
{
  for (const Stencil &s : *ctx.stencils)
  {
    if (ctx.mask != nullptr && (*ctx.mask)[static_cast<std::size_t>(s.v)] == 0)
    {
      continue;
    }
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
std::vector<Stencil> buildStencils(const LiveCdt &mesh, const std::vector<int> &ball, const StencilInputs &in)
{
  std::vector<Stencil> stencils;
  for (const int v : ball)
  {
    const std::size_t idx = static_cast<std::size_t>(v);
    if (v < in.originalNodeCount)
    {
      continue; // original chart vertex: pinned forever
    }
    if (idx >= in.brackets->size() || !(*in.brackets)[idx].ok)
    {
      ++in.stats->noBracket;
      continue;
    }
    std::vector<VertexNeighbour> ring = mesh.vertexNeighbours(v, in.quant->scaleX(), in.quant->scaleY());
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

// Weight-only stencils for an explicit vertex set: the tension halo supplies the Laplacian of the ball's
// ring, so it needs ring weights but no chart bracket.
std::vector<Stencil> ringStencils(const LiveCdt &mesh, const std::vector<int> &ids, const Quantizer &quant)
{
  std::vector<Stencil> out;
  out.reserve(ids.size());
  for (const int v : ids)
  {
    std::vector<VertexNeighbour> ring = mesh.vertexNeighbours(v, quant.scaleX(), quant.scaleY());
    if (!ring.empty())
    {
      out.push_back(Stencil{v, std::move(ring)});
    }
  }
  return out;
}

// The stencils a relaxation actually writes, plus the free 1-ring halo the biharmonic term reads through.
std::vector<int> withFreeHalo(const std::vector<Stencil> &stencils, const std::vector<char> &inLocal,
                              int originalNodeCount)
{
  std::vector<int> ids;
  ids.reserve(stencils.size());
  for (const Stencil &s : stencils)
  {
    ids.push_back(s.v);
  }
  for (const Stencil &s : stencils)
  {
    for (const VertexNeighbour &nb : s.ring)
    {
      const std::size_t idx = static_cast<std::size_t>(nb.v);
      if (inLocal[idx] == 0 && nb.v >= originalNodeCount)
      {
        ids.push_back(nb.v);
      }
    }
  }
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  return ids;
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

// --- #203 opt-in tension: damped biharmonic correction on the same 1-ring stencils ----------------
// The harmonic average above is a first-order elastic: it cannot carry a contour's normal slope across a
// strip, which is why the global solver adds a biharmonic term (Smith & Wessel 1990; Bobenko &
// Springborn 2007). Locally the same term is one Laplacian of the Laplacian, evaluated on the ball with
// its free 1-ring halo and u = 0 on pinned chart vertices (zero-curvature boundary):
//   u_i = sum_j w_ij (z_j - z_i) / W_i          (discrete mean curvature at i, metres)
//   c_i = sum_j w_ij (u_j - u_i) / W_i          (its own mean curvature: the 4th-order term)
//   z_i <- z_i + omega * c_i                    (damped, bracket-clamped; omega <= 0.5 keeps the 1D symbol
//                                                cos k + omega sin^4(k/2) inside [-1, 1])
// Linear precision survives: u = 0 and c = 0 on an affine surface. omega = 0 keeps the pure harmonic
// sweep, so this is an experiment and never the product default (#161).
struct TensionCtx
{
  const std::vector<Stencil> *stencils = nullptr; // ball + free halo, in vertex order
  const std::vector<char> *inBall = nullptr;      // 1 = the vertex is an unknown of this relaxation
  LocalRelaxStats *stats = nullptr;
  double omega = 0.0;
};

// The two Laplacian fields one tension step reads: W_i (weight sum) and u_i = L z_i / W_i.
void curvatures(const std::vector<Stencil> &stencils, const std::vector<double> &z, std::vector<double> &wsum,
                std::vector<double> &u)
{
  wsum.assign(z.size(), 0.0);
  u.assign(z.size(), 0.0);
  for (const Stencil &s : stencils)
  {
    double w = 0.0;
    double acc = 0.0;
    for (const VertexNeighbour &nb : s.ring)
    {
      w += nb.weight;
      acc += nb.weight * z[static_cast<std::size_t>(nb.v)];
    }
    wsum[static_cast<std::size_t>(s.v)] = w;
    u[static_cast<std::size_t>(s.v)] = (acc - w * z[static_cast<std::size_t>(s.v)]) / w;
  }
}

// One vertex's damped biharmonic correction on top of the harmonic target already in `next`.
void tensionVertex(const Stencil &s, const std::vector<double> &u, std::vector<double> &next, const TensionCtx &ctx,
                   const NodeBracket &b)
{
  const std::size_t i = static_cast<std::size_t>(s.v);
  double acc = 0.0;
  double w = 0.0;
  for (const VertexNeighbour &nb : s.ring)
  {
    w += nb.weight;
    acc += nb.weight * u[static_cast<std::size_t>(nb.v)];
  }
  const double corr = ctx.omega * (acc / w - u[i]);
  if (corr == 0.0)
  {
    return;
  }
  const double cand = next[i] + corr;
  next[i] = std::clamp(cand, b.lo, b.hi);
  if (next[i] != cand)
  {
    ++ctx.stats->clamped;
  }
}

void tensionCorrect(const TensionCtx &ctx, const std::vector<double> &z, std::vector<double> &next,
                    const std::vector<NodeBracket> &brackets)
{
  std::vector<double> wsum;
  std::vector<double> u;
  curvatures(*ctx.stencils, z, wsum, u);
  for (const Stencil &s : *ctx.stencils)
  {
    const std::size_t i = static_cast<std::size_t>(s.v);
    if ((*ctx.inBall)[i] != 0)
    {
      tensionVertex(s, u, next, ctx, brackets[i]);
    }
  }
}

// The opt-in sweeps: each one is the harmonic average of the elastic followed by the biharmonic correction,
// both reading the same previous buffer. Linear precision carries over (u = 0 and c = 0 on a plane).
struct TensionRun
{
  LiveCdt *mesh = nullptr;
  const std::vector<Stencil> *stencils = nullptr; // unknowns plus the free halo the 4th-order term reads
  const std::vector<Stencil> *unknowns = nullptr; // what the relaxation is allowed to write
  const std::vector<char> *mask = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  const Quantizer *quant = nullptr;
  int sweeps = 0;
  double omega = 0.0;
  LocalRelaxStats *stats = nullptr;
};

void runTensionSweeps(const TensionRun &run)
{
  std::vector<double> z(static_cast<std::size_t>(run.mesh->vertexCount()));
  for (std::size_t v = 0; v < z.size(); ++v)
  {
    z[v] = run.mesh->depth(static_cast<int>(v));
  }
  SweepCtx harm{run.stencils, run.brackets, run.stats, run.mask};
  TensionCtx tens{run.stencils, run.mask, run.stats, run.omega};
  std::vector<double> next = z;
  for (int it = 0; it < run.sweeps; ++it)
  {
    next = z;
    sweepOnce(harm, z, next);
    tensionCorrect(tens, z, next, *run.brackets);
    z.swap(next);
  }
  writeBack(*run.mesh, *run.unknowns, z, *run.stats);
}

// The tension path of one call: the unknown stencils are unchanged, a free 1-ring halo is added so the
// 4th-order term can read the Laplacian one ring beyond the unknowns.
void relaxWithTension(const std::vector<Stencil> &stencils, const StencilInputs &in, const LocalRelaxParams &params)
{
  std::vector<char> mask(static_cast<std::size_t>(in.mesh->vertexCount()), 0);
  for (const Stencil &s : stencils)
  {
    mask[static_cast<std::size_t>(s.v)] = 1;
  }
  const std::vector<int> ids = withFreeHalo(stencils, mask, in.originalNodeCount);
  const std::vector<Stencil> extended = ringStencils(*in.mesh, ids, *in.quant);
  runTensionSweeps(TensionRun{in.mesh, &extended, &stencils, &mask, in.brackets, in.quant, params.sweeps,
                              params.tensionOmega, in.stats});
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
    for (const int nb : mesh_->ringVertices(ball[head]))
    {
      const std::size_t idx = static_cast<std::size_t>(nb);
      if (seen[idx] != 0 || lengthM(mesh_->vertex(nb), centre) > radiusM)
      {
        continue;
      }
      seen[idx] = 1;
      ball.push_back(nb);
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
  StencilInputs in{mesh_, quant_, brackets_, originalNodeCount_, &stats};
  const std::vector<Stencil> stencils = buildStencils(*mesh_, ball, in);
  if (stencils.empty())
  {
    return stats;
  }
  if (params.tensionOmega <= 0.0)
  {
    runSweeps(*mesh_, stencils, *brackets_, params.sweeps, stats);
    return stats;
  }
  relaxWithTension(stencils, in, params);
  return stats;
}

} // namespace leadline
