#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>
#include <random>
#include <utility>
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

struct Small
{
  std::size_t n = 0;
  std::vector<double> h; // by rows
  BoundedQuadratic q;
  std::vector<double> x0;
  std::vector<double> start;
};

double draw(std::mt19937 &rng) { return 2.0 * (static_cast<double>(rng()) / 4294967295.0) - 1.0; }

std::function<void(const std::vector<double> &, std::vector<double> &)> timesRows(std::vector<double> rows)
{
  return [h = std::move(rows)](const std::vector<double> &in, std::vector<double> &out)
  {
    out.assign(in.size(), 0.0);
    for (std::size_t k = 0; k < h.size(); ++k)
    {
      out[k / in.size()] += h[k] * in[k % in.size()];
    }
  };
}

Small smallProblem(std::mt19937 &rng)
{
  Small s;
  s.n = 2 + rng() % 3;
  std::vector<double> a(s.n * s.n), scale(s.n);
  std::generate(a.begin(), a.end(), [&] { return draw(rng); });
  std::generate(scale.begin(), scale.end(), [&] { return std::exp(2.0 * draw(rng)); });
  s.h.assign(s.n * s.n, 0.0);
  for (std::size_t k = 0; k < s.n * s.n * s.n; ++k)
  {
    const std::size_t i = k / (s.n * s.n), j = k / s.n % s.n, l = k % s.n;
    s.h[i * s.n + j] += (a[l * s.n + i] * a[l * s.n + j] + (i == j ? 0.1 : 0.0)) * scale[i] * scale[j];
  }
  s.q.apply = timesRows(s.h);
  for (std::size_t i = 0; i < s.n; ++i)
  {
    const double middle = 1.5 * draw(rng), half = std::max(0.0, 2.5 * draw(rng)); // half of the intervals are points
    s.q.diagonal.push_back(s.h[i * s.n + i]);
    s.q.least.push_back(middle - half);
    s.q.most.push_back(middle + half);
    s.x0.push_back(4.0 * draw(rng));
    s.start.push_back(4.0 * draw(rng));
  }
  return s;
}

// Row `i` of H (x - x0) solved for x[i]; sweeps of it over the unknowns that `side` leaves free.
std::vector<double> withSides(const Small &s, std::size_t side)
{
  std::vector<double> x = s.x0;
  std::vector<char> open(s.n, 0);
  for (std::size_t i = 0; i < s.n; ++i, side /= 3)
  {
    open[i] = side % 3 == 2 ? 1 : 0;
    x[i] = open[i] != 0 ? x[i] : (side % 3 == 0 ? s.q.least[i] : s.q.most[i]);
  }
  for (int sweep = 0; sweep < 400; ++sweep)
  {
    for (std::size_t i = 0; i < s.n; ++i)
    {
      double force = 0.0;
      for (std::size_t j = 0; j < s.n; ++j)
      {
        force += s.h[i * s.n + j] * (x[j] - s.x0[j]);
      }
      x[i] -= open[i] != 0 ? force / s.q.diagonal[i] : 0.0;
    }
  }
  return x;
}

double energy(const Small &s, const std::vector<double> &x)
{
  double sum = 0.0;
  for (std::size_t k = 0; k < s.h.size(); ++k)
  {
    sum += 0.5 * s.h[k] * (x[k / s.n] - s.x0[k / s.n]) * (x[k % s.n] - s.x0[k % s.n]);
  }
  return sum;
}

// Every unknown at its least, at its most or free: the best of all combinations that keep to the bounds.
std::vector<double> byTryingAll(const Small &s)
{
  std::vector<double> best;
  const auto all = static_cast<std::size_t>(std::lround(std::pow(3.0, static_cast<double>(s.n))));
  for (std::size_t side = 0; side < all; ++side)
  {
    const std::vector<double> x = withSides(s, side);
    bool in = true;
    for (std::size_t i = 0; i < s.n; ++i)
    {
      in = in && x[i] >= s.q.least[i] - 1e-9 && x[i] <= s.q.most[i] + 1e-9;
    }
    if (in && (best.empty() || energy(s, x) < energy(s, best)))
    {
      best = x;
    }
  }
  return best;
}

double farthestApart(const std::vector<double> &a, const std::vector<double> &b)
{
  double most = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    most = std::isnan(a[i]) || std::abs(a[i] - b[i]) > most ? std::abs(a[i] - b[i]) : most;
  }
  return most;
}

BoundedQuadraticStatus statusOf(const BoundedQuadratic &q, const std::vector<double> &x0)
{
  std::vector<double> x(kCount, 0.5);
  const BoundedQuadraticStatus status = solveBoundedQuadratic(q, x0, 1e-8, 1000, x).status;
  CHECK(x == std::vector<double>(kCount, 0.5)); // only an answer is written
  return status;
}

} // namespace

LL_TEST(bounded_quadratic_agrees_with_trying_all_sides)
{
  std::mt19937 rng(280);
  for (int k = 0; k < 1000; ++k)
  {
    const Small s = smallProblem(rng);
    std::vector<double> x = s.start;
    REQUIRE(solveBoundedQuadratic(s.q, s.x0, 1e-8, 20000, x).converged());
    REQUIRE(farthestApart(x, byTryingAll(s)) < 1e-5);
  }
}

// Review of #280: the start itself was the answer, the goal was 0, and the steps went down to 0 / 0.
LL_TEST(bounded_quadratic_returns_a_start_inside_the_bounds)
{
  std::mt19937 rng(281);
  for (int k = 0; k < 200; ++k)
  {
    Small s = smallProblem(rng);
    for (std::size_t i = 0; i < s.n; ++i)
    {
      s.q.least[i] = std::min(s.q.least[i], s.x0[i]);
      s.q.most[i] = std::max(s.q.most[i], s.x0[i]);
    }
    std::vector<double> x = s.start;
    const BoundedQuadraticStats stats = solveBoundedQuadratic(s.q, s.x0, 1e-4, 20000, x);
    REQUIRE(stats.converged() && stats.products == 0);
    REQUIRE(x == s.x0);
    // Past a bound by rounding only: the share of nothing is nothing, and the numbers do not go that far down.
    s.q.most[0] = std::nextafter(s.x0[0], -10.0);
    s.q.least[0] = std::min(s.q.least[0], s.q.most[0]);
    x = s.start;
    REQUIRE(solveBoundedQuadratic(s.q, s.x0, 1e-4, 2000, x).converged());
    REQUIRE(farthestApart(x, s.x0) < 1e-9);
  }
}

LL_TEST(bounded_quadratic_refuses_what_is_not_a_problem)
{
  constexpr double kInf = std::numeric_limits<double>::infinity();
  constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
  const std::vector<double> x0(kCount, 20.0);
  const auto with = [](std::vector<double> BoundedQuadratic::*field, double value)
  {
    BoundedQuadratic q = beam();
    (q.*field)[7] = value;
    return q;
  };
  for (const double diagonal : {0.0, -1.0, kInf, kNan})
  {
    CHECK(statusOf(with(&BoundedQuadratic::diagonal, diagonal), x0) == BoundedQuadraticStatus::BadInput);
  }
  for (const double least : {10.5, kInf, kNan})
  {
    CHECK(statusOf(with(&BoundedQuadratic::least, least), x0) == BoundedQuadraticStatus::BadInput);
  }
  for (const double most : {-10.5, -kInf, kNan})
  {
    CHECK(statusOf(with(&BoundedQuadratic::most, most), x0) == BoundedQuadraticStatus::BadInput);
  }
  CHECK(statusOf(beam(), std::vector<double>(kCount, kNan)) == BoundedQuadraticStatus::BadInput);
  CHECK(statusOf(beam(), std::vector<double>(kCount - 1, 20.0)) == BoundedQuadraticStatus::BadInput);
  std::vector<double> x(kCount, kNan);
  CHECK(solveBoundedQuadratic(beam(), x0, 1e-8, 1000, x).status == BoundedQuadraticStatus::BadInput);
}

// Numbers that go bad on the way, and an H that is not what the caller said.
LL_TEST(bounded_quadratic_tells_when_it_broke)
{
  const std::vector<double> x0(kCount, 20.0);
  for (const int bad : {5, 21, 24, 30})
  {
    BoundedQuadratic q = beam();
    int asked = 0;
    q.apply = [&, bad](const std::vector<double> &in, std::vector<double> &out)
    {
      bend(in, out);
      out[7] = ++asked == bad ? std::numeric_limits<double>::quiet_NaN() : out[7];
    };
    CHECK(statusOf(q, x0) == BoundedQuadraticStatus::Broken);
  }
  // A top instead of a bottom, first with no bound to meet on the way to it.
  BoundedQuadratic q = beam();
  q.least.assign(kCount, -100.0);
  q.most.assign(kCount, 100.0);
  q.least[3] = q.most[3] = 0.5;
  q.apply = [](const std::vector<double> &in, std::vector<double> &out)
  {
    bend(in, out);
    std::transform(out.begin(), out.end(), out.begin(), [](double v) { return -v; });
  };
  CHECK(statusOf(q, x0) == BoundedQuadraticStatus::Broken);
  q.least.assign(kCount, 0.5);
  CHECK(statusOf(q, x0) == BoundedQuadraticStatus::Broken);
}

LL_TEST(bounded_quadratic_has_nothing_to_do_without_unknowns)
{
  std::vector<double> x;
  const BoundedQuadraticStats stats = solveBoundedQuadratic({bend, {}, {}, {}}, {}, 1e-8, 1000, x);
  CHECK(stats.converged() && stats.products == 0);
}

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
  CHECK(stats.converged());
  CHECK(heldInBalance(q, x0, x) > 2);
  CHECK(x[8] < 1.0 + 1e-12);
  // From any other start it is the same answer: a start on the wrong bounds has to come off them.
  std::vector<double> y(kCount, -10.0);
  CHECK(solveBoundedQuadratic(q, x0, 1e-8, 100000, y).converged());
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
  CHECK(solveBoundedQuadratic(q, std::vector<double>(kCount, 0.0), 1e-8, 25, x).status ==
        BoundedQuadraticStatus::OutOfProducts);
  CHECK(x == std::vector<double>(kCount, 0.0));
}

// Bounds that do not touch change nothing at all.
LL_TEST(bounded_quadratic_keeps_an_answer_inside_its_bounds)
{
  const std::vector<double> x0(kCount, 1.25);
  std::vector<double> x = x0;
  CHECK(solveBoundedQuadratic(beam(), x0, 1e-8, 1000, x).converged());
  CHECK(std::all_of(x.begin(), x.end(), [](double v) { return std::abs(v - 1.25) < 1e-12; }));
}
