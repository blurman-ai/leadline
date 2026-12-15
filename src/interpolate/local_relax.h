#pragma once

#include <vector>

#include "cdt.h"
#include "quantizer.h"

namespace leadline
{

// Chart bracket [lo, hi] of one inserted vertex: the ladder rung pair its insertion evidence sits in.
// ok=false means no honest bracket — the vertex then keeps its proposal height through every sweep.
struct NodeBracket
{
  bool ok = false;
  double lo = 0.0;
  double hi = 0.0;
};

// BRIEF §1.1 step 3 as a local iteration instead of one global solve. The elastic is a mean-value weighted
// Laplacian on the barrier-guarded 1-ring (Floater 2003, *Mean value coordinates*, CAGD 20(1):19-27), swept
// synchronously (Briggs 1974, *Machine contouring using minimum curvature*, Geophysics 39(1):39-48; Smith &
// Wessel 1990 as cited in DECISIONS 2026-12-14). Mean-value weights are positive and linear-precise, so the
// stencil reproduces a plane exactly; #203 replaced the inverse-distance weights that biased the GR4APP12
// interior 15-41 m shallow (#201). radiusM is the relaxation length in world metres, so the support follows
// the chart's own scale rather than a hop count.
struct LocalRelaxParams
{
  double radiusM = 250.0;    // neighbourhood radius of one relaxation (world m), the relaxation length
  int sweeps = 4;            // Jacobi sweeps per insertion; #215 biharmonic mode: max CG iterations
  double tensionOmega = 0.0; // #203 opt-in: damped biharmonic correction per sweep (0 = harmonic elastic only)
  bool biharmonic = false;   // #215 opt-in: local biharmonic ball solve instead of explicit Jacobi sweeps
};

// Summed over the insertion loop; ballMax is the largest single neighbourhood seen.
struct LocalRelaxStats
{
  int calls = 0;             // insertions that relaxed a neighbourhood
  int ballMax = 0;           // largest neighbourhood (vertices, boundary included)
  int relaxedNodes = 0;      // free vertices entered into the sweeps
  int written = 0;           // heights the relaxation actually changed
  int noBracket = 0;         // swept free vertices without a chart bracket: they hold their proposal height
  int clamped = 0;           // updates pushed back onto a bracket edge (summed over sweeps)
  int clampedLo = 0;         // #215 diagnostic: bracket clamps at the shallow edge
  int clampedHi = 0;         // #215 diagnostic: bracket clamps at the deep edge
  long long solverIters = 0; // #215 diagnostic: CG iterations summed over biharmonic holes
  double maxShiftM = 0.0;    // largest |settled - proposal| over written vertices
};

inline void accumulateRelaxStats(LocalRelaxStats &into, const LocalRelaxStats &one)
{
  into.calls += one.calls;
  into.ballMax = one.ballMax > into.ballMax ? one.ballMax : into.ballMax;
  into.relaxedNodes += one.relaxedNodes;
  into.written += one.written;
  into.noBracket += one.noBracket;
  into.clamped += one.clamped;
  into.clampedLo += one.clampedLo;
  into.clampedHi += one.clampedHi;
  into.solverIters += one.solverIters;
  into.maxShiftM = one.maxShiftM > into.maxShiftM ? one.maxShiftM : into.maxShiftM;
}

// The #200 relaxation of one live mesh, reusable across the insertion loop. Lengths are converted through
// the chart's Quantizer, so the relaxation length is metres even where grid units are not (task 133's
// per-axis chart grid) and the stencil weights are metric rather than grid-dependent.
//
// relax(seed) settles the free depths inside the neighbourhood of `seed`. Only appended vertices are
// written — the chart prefix is pinned by LiveCdt::setDepth — and every settled height stays inside its
// chart bracket. Vertices outside the ball hold their current depth, which is the Dirichlet boundary of
// the local problem. Deterministic: fixed vertex order, synchronous sweeps, coordinate-ordered stencils.
class LocalRelaxer
{
public:
  LocalRelaxer(LiveCdt &mesh, const Quantizer &quant, const std::vector<NodeBracket> &brackets, int originalNodeCount);

  [[nodiscard]] LocalRelaxStats relax(int seed, const LocalRelaxParams &params);

private:
  [[nodiscard]] double lengthM(const Point &a, const Point &b) const;
  [[nodiscard]] std::vector<int> collectBall(int seed, double radiusM) const;

  LiveCdt *mesh_;
  const Quantizer *quant_;
  const std::vector<NodeBracket> *brackets_;
  int originalNodeCount_ = 0;
};

} // namespace leadline
