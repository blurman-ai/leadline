#pragma once

#include <functional>
#include <vector>

namespace leadline
{

// Least of (x - x0)' H (x - x0) / 2 with every unknown in its own interval (#280).
struct BoundedQuadratic
{
  std::function<void(const std::vector<double> &, std::vector<double> &)> apply; // out = H in; H positive definite
  std::vector<double> diagonal;                                                  // of H, positive
  std::vector<double> least;                                                     // an interval may be a point
  std::vector<double> most;
};

struct BoundedQuadraticStats
{
  int products = 0; // with H
  bool converged = false;
};

// Modified proportioning with reduced gradient projections (Dostál & Schöberl 2005, Comput. Optim. Appl. 30:23-43):
// conjugate gradients on the unknowns between their bounds, a projected step where a bound is met, and a step off the
// bounds where those push the wrong way. The energy falls in every step, so it cannot go round in circles as an active
// set can. `x` is the start on entry. Ends when no unknown's own optimum is farther away than `tolerance` times the
// farthest one at `x0` brought into the bounds, or after `mostProducts`.
BoundedQuadraticStats solveBoundedQuadratic(const BoundedQuadratic &q, const std::vector<double> &x0, double tolerance,
                                            int mostProducts, std::vector<double> &x);

} // namespace leadline
