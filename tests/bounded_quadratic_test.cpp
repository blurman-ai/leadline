#include <algorithm>
#include <cmath>
#include <cstddef>
#include <vector>

#include "interpolate/bounded_quadratic.h"
#include "test_harness.h"

using namespace leadline;

namespace
{

constexpr std::size_t kCount = 60;

// Bending of a beam with some tension, both ends held by the rows beyond them.
void bend(const std::vector<double> &v, std::vector<double> &out)
{
  const auto second = [](const std::vector<double> &a, std::size_t i)
  { return 2.0 * a[i] - (i > 0 ? a[i - 1] : 0.0) - (i + 1 < a.size() ? a[i + 1] : 0.0); };
  std::vector<double> once(v.size());
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    once[i] = second(v, i);
  }
  out.resize(v.size());
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    out[i] = second(once, i) + 0.05 * once[i];
  }
}

BoundedQuadratic beam()
{
  BoundedQuadratic q;
  q.apply = bend;
  q.diagonal.assign(kCount, 6.1);
  q.least.assign(kCount, -10.0);
  q.most.assign(kCount, 10.0);
  return q;
}

// Checks the conditions of a minimum and counts the unknowns at a bound.
int heldInBalance(const BoundedQuadratic &q, const std::vector<double> &x0, const std::vector<double> &x)
{
  std::vector<double> d(kCount), force;
  std::transform(x.begin(), x.end(), x0.begin(), d.begin(), [](double a, double b) { return a - b; });
  bend(d, force);
  int held = 0;
  for (std::size_t i = 0; i < kCount; ++i)
  {
    CHECK(x[i] >= q.least[i] && x[i] <= q.most[i]);
    const bool low = x[i] <= q.least[i];
    const bool high = x[i] >= q.most[i];
    held += low || high ? 1 : 0;
    CHECK(low || force[i] <= 1e-6);
    CHECK(high || force[i] >= -1e-6);
  }
  return held;
}

} // namespace

// The answer is the one with no force between the bounds and only outward force at them (Karush, Kuhn & Tucker).
LL_TEST(bounded_quadratic_meets_the_conditions_of_a_minimum)
{
  BoundedQuadratic q = beam();
  std::vector<double> x0(kCount);
  for (std::size_t i = 0; i < kCount; ++i)
  {
    x0[i] = 3.0 * std::sin(0.2 * static_cast<double>(i));
  }
  std::fill(q.most.begin() + 5, q.most.begin() + 12, 1.0);
  std::fill(q.least.begin() + 20, q.least.begin() + 26, -2.0);
  q.least[40] = q.most[40] = 0.5;
  std::vector<double> x = x0;
  const BoundedQuadraticStats stats = solveBoundedQuadratic(q, x0, 1e-8, 100000, x);
  CHECK(stats.converged);
  CHECK(heldInBalance(q, x0, x) > 2);
  CHECK(x[8] < 1.0 + 1e-12);
  // From any other start it is the same answer: a start on the wrong bounds has to come off them.
  std::vector<double> y(kCount, -10.0);
  CHECK(solveBoundedQuadratic(q, x0, 1e-8, 100000, y).converged);
  for (std::size_t i = 0; i < kCount; ++i)
  {
    CHECK(std::abs(x[i] - y[i]) < 1e-3);
  }
}

LL_TEST(bounded_quadratic_tells_when_it_did_not_converge)
{
  BoundedQuadratic q = beam();
  std::fill(q.most.begin() + 5, q.most.begin() + 12, -1.0);
  std::vector<double> x(kCount, 0.0);
  CHECK(!solveBoundedQuadratic(q, std::vector<double>(kCount, 0.0), 1e-8, 25, x).converged);
}

// Bounds that do not touch change nothing at all.
LL_TEST(bounded_quadratic_keeps_an_answer_inside_its_bounds)
{
  const std::vector<double> x0(kCount, 1.25);
  std::vector<double> x = x0;
  CHECK(solveBoundedQuadratic(beam(), x0, 1e-8, 1000, x).converged);
  CHECK(std::all_of(x.begin(), x.end(), [](double v) { return std::abs(v - 1.25) < 1e-12; }));
}
