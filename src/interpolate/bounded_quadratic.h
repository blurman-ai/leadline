#pragma once

#include <functional>
#include <vector>

#include "worker_team.h"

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

enum class BoundedQuadraticStatus : char
{
  Converged,
  OutOfProducts,
  BadInput, // sizes, a diagonal that is not positive, an empty interval, or a number that is not finite
  Broken    // H gave a number that is not finite, or no positive curvature
};

struct BoundedQuadraticStats
{
  int products = 0; // with H
  BoundedQuadraticStatus status = BoundedQuadraticStatus::OutOfProducts;

  [[nodiscard]] bool converged() const { return status == BoundedQuadraticStatus::Converged; }
};

// Modified proportioning with reduced gradient projections (Dostál & Schöberl 2005, Comput. Optim. Appl. 30:23-43):
// conjugate gradients on the unknowns between their bounds, a projected step where a bound is met, and a step off the
// bounds where those push the wrong way. The energy falls in every step, so it cannot go round in circles as an active
// set can. Ends when no unknown's own optimum is farther away than `tolerance` times the farthest one at `x0` brought
// into the bounds, or than rounding of the numbers in `x0` and there lets one tell; or after `mostProducts`. An `x0`
// inside the bounds is the answer itself. `x` is the start on entry and changes only if the answer converged.
BoundedQuadraticStats solveBoundedQuadratic(const BoundedQuadratic &q, const std::vector<double> &x0, double tolerance,
                                            int mostProducts, std::vector<double> &x);

} // namespace leadline
