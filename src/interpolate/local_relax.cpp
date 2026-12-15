#include "interpolate/local_relax.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>
#include <vector>

#include "interpolate/local_relax_qp.h"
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

// Clamp one candidate height into its bracket and count the side (#215 diagnostic). Shared by the
// Jacobi sweep, the damped tension correction and the biharmonic final safety clamp.
void clampCounted(double cand, const NodeBracket &b, double &out, LocalRelaxStats &stats)
{
  out = std::clamp(cand, b.lo, b.hi);
  if (out == cand)
  {
    return;
  }
  ++stats.clamped;
  if (cand < b.lo)
  {
    ++stats.clampedLo;
  }
  else
  {
    ++stats.clampedHi;
  }
}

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
    clampCounted(acc / wsum, b, next[static_cast<std::size_t>(s.v)], *ctx.stats);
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
  clampCounted(next[i] + corr, b, next[i], *ctx.stats);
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

// --- #215 opt-in local biharmonic ball solve ------------------------------------------------
// Smith & Wessel (1990) continuous-curvature (minimum-curvature) spline energy, Botsch & Kobbelt (2004)
// local biharmonic modelling, Floater (2003) mean-value linear-precise weights. Instead of the explicit
// damped Jacobi correction of #203 (whose fixed point is not solved), this minimizes the discrete
// biharmonic energy over the free ball unknowns:
//   E(z) = sum_{k in U + 1-ring halo} r_k^2,   r_k = W_k z_k - sum_j w_kj z_j
// with every vertex outside the ball held fixed (Dirichlet), originals pinned. E is a small symmetric
// positive-definite normal system B^T B on the unknowns; a Jacobi-preconditioned CG solves it matrix-free.
// Bracket limits are enforced by a deterministic active set, so affine data stays a fixed point and
// slopes carried across a strip come from the minimized curvature instead of a local averaging step.

struct RowTerm
{
  int u = -1;         // unknown slot
  double coeff = 0.0; // B[k][u]
};

struct SupportRow
{
  int v = -1;
  double wsum = 0.0;
  std::vector<VertexNeighbour> ring;
  std::vector<RowTerm> terms; // B row restricted to the unknown columns
};

// One ball solve: unknowns (free ball stencils), their 1-ring halo energy rows, full-mesh depth buffer
// and the bracket active-set state.
struct BiharmonicProblem
{
  LiveCdt *mesh = nullptr;
  const Quantizer *quant = nullptr;
  const std::vector<Stencil> *stencils = nullptr;
  const std::vector<NodeBracket> *brackets = nullptr;
  const LocalRelaxParams *params = nullptr;
  LocalRelaxStats *stats = nullptr;
  std::vector<int> unknownVerts; // U slot -> mesh vertex
  std::vector<int> unknownIndex; // mesh vertex -> U slot (-1 outside)
  std::vector<double> z;         // full mesh depth buffer (fixed outside, updated in U)
  std::vector<SupportRow> rows;  // energy rows
  std::vector<double> diag;      // normal diagonal preconditioner
  std::vector<char> fixed;       // 0 free, 1 clamped at lo, 2 clamped at hi
  int unknowns = 0;
};

std::vector<int> withRingHalo(const std::vector<Stencil> &stencils)
{
  std::vector<int> ids;
  ids.reserve(stencils.size() * 4);
  for (const Stencil &s : stencils)
  {
    ids.push_back(s.v);
    for (const VertexNeighbour &nb : s.ring)
    {
      ids.push_back(nb.v);
    }
  }
  std::sort(ids.begin(), ids.end());
  ids.erase(std::unique(ids.begin(), ids.end()), ids.end());
  return ids;
}

void attachRowTerms(SupportRow &row, const std::vector<int> &unknownIndex)
{
  const int self = unknownIndex[static_cast<std::size_t>(row.v)];
  if (self >= 0)
  {
    row.terms.push_back(RowTerm{self, row.wsum});
  }
  for (const VertexNeighbour &nb : row.ring)
  {
    const int u = unknownIndex[static_cast<std::size_t>(nb.v)];
    if (u >= 0)
    {
      row.terms.push_back(RowTerm{u, -nb.weight});
    }
  }
}

void initBiharmonicUnknowns(BiharmonicProblem &p, const StencilInputs &in, const std::vector<Stencil> &stencils)
{
  const std::size_t vertexCount = static_cast<std::size_t>(in.mesh->vertexCount());
  p.unknownIndex.assign(vertexCount, -1);
  p.z.assign(vertexCount, 0.0);
  for (std::size_t v = 0; v < vertexCount; ++v)
  {
    p.z[v] = in.mesh->depth(static_cast<int>(v));
  }
  for (const Stencil &s : stencils)
  {
    p.unknownIndex[static_cast<std::size_t>(s.v)] = static_cast<int>(p.unknownVerts.size());
    p.unknownVerts.push_back(s.v);
  }
  p.unknowns = static_cast<int>(p.unknownVerts.size());
}

void initBiharmonicDiag(BiharmonicProblem &p)
{
  p.diag.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (const SupportRow &row : p.rows)
  {
    for (const RowTerm &t : row.terms)
    {
      p.diag[static_cast<std::size_t>(t.u)] += t.coeff * t.coeff;
    }
  }
  for (double &d : p.diag)
  {
    d = d > 0.0 ? d : 1.0;
  }
  p.fixed.assign(static_cast<std::size_t>(p.unknowns), 0);
}

// A halo row whose stencil fell back to inverse-distance weights (wall/boundary star with a sector
// reaching pi) is not linear precising; it would pull an affine surface. Keep only mean-value rows.
bool rowLinearPrecise(const LiveCdt &mesh, const Quantizer &quant, const SupportRow &row)
{
  const Point &c = mesh.vertex(row.v);
  double mx = 0.0;
  double my = 0.0;
  double maxLen = 0.0;
  for (const VertexNeighbour &nb : row.ring)
  {
    const Point &p = mesh.vertex(nb.v);
    const double dx = static_cast<double>(p.x - c.x) / quant.scaleX();
    const double dy = static_cast<double>(p.y - c.y) / quant.scaleY();
    mx += nb.weight * dx;
    my += nb.weight * dy;
    maxLen = std::max(maxLen, std::hypot(dx, dy));
  }
  return std::max(std::abs(mx), std::abs(my)) <= 1e-9 * row.wsum * maxLen;
}

void buildSupportRows(BiharmonicProblem &p, const std::vector<Stencil> &stencils)
{
  const std::vector<int> ids = withRingHalo(stencils);
  std::vector<Stencil> support = ringStencils(*p.mesh, ids, *p.quant);
  p.rows.reserve(support.size());
  for (Stencil &s : support)
  {
    SupportRow row;
    row.v = s.v;
    row.ring = std::move(s.ring);
    for (const VertexNeighbour &nb : row.ring)
    {
      row.wsum += nb.weight;
    }
    const bool unknown = p.unknownIndex[static_cast<std::size_t>(row.v)] >= 0;
    if (!unknown && !rowLinearPrecise(*p.mesh, *p.quant, row))
    {
      continue;
    }
    attachRowTerms(row, p.unknownIndex);
    p.rows.push_back(std::move(row));
  }
}

bool buildBiharmonicProblem(BiharmonicProblem &p, const StencilInputs &in, const std::vector<Stencil> &stencils,
                            const LocalRelaxParams &params)
{
  p.mesh = in.mesh;
  p.quant = in.quant;
  p.stencils = &stencils;
  p.brackets = in.brackets;
  p.params = &params;
  p.stats = in.stats;
  initBiharmonicUnknowns(p, in, stencils);
  buildSupportRows(p, stencils);
  initBiharmonicDiag(p);
  return !p.rows.empty() && p.unknowns > 0;
}

void biharmonicResiduals(const BiharmonicProblem &p, std::vector<double> &r)
{
  r.resize(p.rows.size());
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    const SupportRow &row = p.rows[k];
    double acc = row.wsum * p.z[static_cast<std::size_t>(row.v)];
    for (const VertexNeighbour &nb : row.ring)
    {
      acc -= nb.weight * p.z[static_cast<std::size_t>(nb.v)];
    }
    r[k] = acc;
  }
}

void biharmonicGradient(const BiharmonicProblem &p, const std::vector<double> &r, std::vector<double> &g)
{
  g.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    for (const RowTerm &t : p.rows[k].terms)
    {
      g[static_cast<std::size_t>(t.u)] += t.coeff * r[k];
    }
  }
}

// Matrix-free B^T B applied to an unknown-slot vector (fixed slots carry zero).
void biharmonicNormal(const BiharmonicProblem &p, const std::vector<double> &v, std::vector<double> &out,
                      std::vector<double> &rowScratch)
{
  rowScratch.assign(p.rows.size(), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    double acc = 0.0;
    for (const RowTerm &t : p.rows[k].terms)
    {
      acc += t.coeff * v[static_cast<std::size_t>(t.u)];
    }
    rowScratch[k] = acc;
  }
  out.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (std::size_t k = 0; k < p.rows.size(); ++k)
  {
    for (const RowTerm &t : p.rows[k].terms)
    {
      out[static_cast<std::size_t>(t.u)] += t.coeff * rowScratch[k];
    }
  }
}

double dotAll(const std::vector<double> &a, const std::vector<double> &b)
{
  double sum = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    sum += a[i] * b[i];
  }
  return sum;
}

struct CgState
{
  std::vector<double> r;
  std::vector<double> pre;
  std::vector<double> dir;
  std::vector<double> ap;
  std::vector<double> rowScratch;
};

void cgPrecondition(const BiharmonicProblem &p, CgState &st)
{
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    st.pre[idx] = p.fixed[idx] == 0 ? st.r[idx] / p.diag[idx] : 0.0;
  }
}

void cgUpdate(const BiharmonicProblem &p, const CgState &st, double alpha, std::vector<double> &delta)
{
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    if (p.fixed[idx] == 0)
    {
      delta[idx] += alpha * st.dir[idx];
    }
  }
}

void cgResidual(const BiharmonicProblem &p, CgState &st, double alpha)
{
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    if (p.fixed[idx] == 0)
    {
      st.r[idx] -= alpha * st.ap[idx];
    }
  }
}

void cgNextDirection(const BiharmonicProblem &p, CgState &st, double &rz)
{
  cgPrecondition(p, st);
  const double rzNew = dotAll(st.r, st.pre);
  const double beta = rz > 0.0 ? rzNew / rz : 0.0;
  rz = rzNew;
  for (std::size_t u = 0; u < st.dir.size(); ++u)
  {
    st.dir[u] = st.pre[u] + beta * st.dir[u];
  }
}

double cgInit(const BiharmonicProblem &p, const std::vector<double> &rhs, CgState &st)
{
  st.r = rhs;
  st.pre.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  cgPrecondition(p, st);
  st.dir = st.pre;
  return dotAll(st.r, st.pre);
}

// Preconditioned CG on the free unknown slots. Returns the number of iterations actually run.
int biharmonicCg(const BiharmonicProblem &p, const std::vector<double> &rhs, std::vector<double> &delta)
{
  delta.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  const double rhsNorm = std::sqrt(dotAll(rhs, rhs));
  if (p.params->sweeps <= 0 || !(rhsNorm > 0.0))
  {
    return 0;
  }
  CgState st;
  double rz = cgInit(p, rhs, st);
  for (int it = 0; it < p.params->sweeps; ++it)
  {
    biharmonicNormal(p, st.dir, st.ap, st.rowScratch);
    const double denom = dotAll(st.dir, st.ap);
    if (!(denom > 0.0))
    {
      return it;
    }
    const double alpha = rz / denom;
    cgUpdate(p, st, alpha, delta);
    cgResidual(p, st, alpha);
    if (std::sqrt(dotAll(st.r, st.r)) <= 1e-9 * rhsNorm)
    {
      return it + 1;
    }
    cgNextDirection(p, st, rz);
  }
  return p.params->sweeps;
}

void projectBounds(BiharmonicProblem &p, bool &changed)
{
  changed = false;
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    if (p.fixed[idx] != 0)
    {
      continue;
    }
    const int v = p.unknownVerts[idx];
    const NodeBracket &b = (*p.brackets)[static_cast<std::size_t>(v)];
    double &z = p.z[static_cast<std::size_t>(v)];
    if (z >= b.lo && z <= b.hi)
    {
      continue;
    }
    const bool low = z < b.lo;
    z = low ? b.lo : b.hi;
    p.fixed[idx] = low ? 1 : 2;
    ++p.stats->clamped;
    ++(low ? p.stats->clampedLo : p.stats->clampedHi);
    changed = true;
  }
}

void releaseBounds(BiharmonicProblem &p, const std::vector<double> &g, double tol, bool &changed)
{
  changed = false;
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    const char state = p.fixed[idx];
    if ((state == 1 && g[idx] < -tol) || (state == 2 && g[idx] > tol))
    {
      p.fixed[idx] = 0;
      changed = true;
    }
  }
}

struct RoundScratch
{
  std::vector<double> r;
  std::vector<double> g;
  std::vector<double> rhs;
  std::vector<double> delta;
};

double biharmonicSolveAndApply(BiharmonicProblem &p, RoundScratch &s, double skipTol)
{
  s.rhs.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    s.rhs[idx] = p.fixed[idx] == 0 ? -s.g[idx] : 0.0;
  }
  const double rhsNorm = std::sqrt(dotAll(s.rhs, s.rhs));
  s.delta.assign(static_cast<std::size_t>(p.unknowns), 0.0);
  if (rhsNorm > skipTol)
  {
    p.stats->solverIters += biharmonicCg(p, s.rhs, s.delta);
  }
  for (int u = 0; u < p.unknowns; ++u)
  {
    const std::size_t idx = static_cast<std::size_t>(u);
    p.z[static_cast<std::size_t>(p.unknownVerts[idx])] += s.delta[idx];
  }
  return rhsNorm;
}

// One active-set round: solve the free correction, apply it, clamp violations; when none was clamped,
// check KKT and release bounds whose gradient points back inside. Returns true when another round is due.
bool biharmonicRound(BiharmonicProblem &p, double skipTol, RoundScratch &s)
{
  biharmonicResiduals(p, s.r);
  biharmonicGradient(p, s.r, s.g);
  const double rhsNorm = biharmonicSolveAndApply(p, s, skipTol);
  bool clamped = false;
  projectBounds(p, clamped);
  if (clamped)
  {
    return true;
  }
  biharmonicResiduals(p, s.r);
  biharmonicGradient(p, s.r, s.g);
  bool released = false;
  releaseBounds(p, s.g, 1e-9 * std::max(1.0, rhsNorm), released);
  return released;
}

double biharmonicSkipTol(const BiharmonicProblem &p)
{
  double zScale = 0.0;
  double maxW = 0.0;
  for (const int v : p.unknownVerts)
  {
    zScale = std::max(zScale, std::abs(p.z[static_cast<std::size_t>(v)]));
  }
  for (const SupportRow &row : p.rows)
  {
    maxW = std::max(maxW, row.wsum);
  }
  return 1e-11 * std::max(1.0, zScale) * maxW * std::sqrt(static_cast<double>(p.unknowns));
}

void finalBracketClamp(BiharmonicProblem &p)
{
  for (int u = 0; u < p.unknowns; ++u)
  {
    const int v = p.unknownVerts[static_cast<std::size_t>(u)];
    const NodeBracket &b = (*p.brackets)[static_cast<std::size_t>(v)];
    double &z = p.z[static_cast<std::size_t>(v)];
    clampCounted(z, b, z, *p.stats);
  }
}

void runBiharmonicSolve(const StencilInputs &in, const std::vector<Stencil> &stencils, const LocalRelaxParams &params)
{
  BiharmonicProblem p;
  if (!buildBiharmonicProblem(p, in, stencils, params))
  {
    return;
  }
  const double skipTol = biharmonicSkipTol(p);
  RoundScratch scratch;
  for (int round = 0; round < 8; ++round)
  {
    if (!biharmonicRound(p, skipTol, scratch))
    {
      break;
    }
  }
  finalBracketClamp(p);
  writeBack(*p.mesh, stencils, p.z, *p.stats);
}

void dispatchRelax(const StencilInputs &in, const std::vector<Stencil> &stencils, const LocalRelaxParams &params)
{
  if (params.biharmonic)
  {
    runBiharmonicSolve(in, stencils, params);
  }
  else if (params.tensionOmega <= 0.0)
  {
    runSweeps(*in.mesh, stencils, *in.brackets, params.sweeps, *in.stats);
  }
  else
  {
    relaxWithTension(stencils, in, params);
  }
}

} // namespace

LocalRelaxer::LocalRelaxer(LiveCdt &mesh, const Quantizer &quant, const std::vector<NodeBracket> &brackets,
                           int originalNodeCount, LocalRelaxChartContext *chartCtx)
    : mesh_(&mesh), quant_(&quant), brackets_(&brackets), originalNodeCount_(originalNodeCount), chartCtx_(chartCtx)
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
  if (params.biharmonicQp)
  {
    return relaxBiharmonicQp(QpRelaxInputs{mesh_, quant_, brackets_, originalNodeCount_, chartCtx_}, seed, params);
  }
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
  dispatchRelax(in, stencils, params);
  return stats;
}

} // namespace leadline
