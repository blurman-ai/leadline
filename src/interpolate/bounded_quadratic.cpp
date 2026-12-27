#include "interpolate/bounded_quadratic.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <functional>
#include <limits>

namespace leadline
{

namespace
{

// Unlike std::max it keeps a NaN on either side.
double larger(double most, double v) { return std::isnan(v) || v > most ? v : most; }

bool allFinite(const std::vector<double> &v)
{
  return std::all_of(v.begin(), v.end(), [](double x) { return std::isfinite(x); });
}

bool usable(const BoundedQuadratic &q, const std::vector<double> &x0, const std::vector<double> &x)
{
  constexpr double kNone = std::numeric_limits<double>::infinity();
  const std::size_t n = x0.size();
  if (x.size() != n || q.diagonal.size() != n || q.least.size() != n || q.most.size() != n)
  {
    return false;
  }
  for (std::size_t i = 0; i < n; ++i)
  {
    // Written so that a NaN fails.
    if (!(q.diagonal[i] > 0.0 && q.least[i] <= q.most[i] && q.least[i] < kNone && q.most[i] > -kNone))
    {
      return false;
    }
  }
  return allFinite(q.diagonal) && allFinite(x0) && allFinite(x);
}

bool inside(const BoundedQuadratic &q, const std::vector<double> &x)
{
  for (std::size_t i = 0; i < x.size(); ++i)
  {
    if (x[i] < q.least[i] || x[i] > q.most[i])
    {
      return false;
    }
  }
  return true;
}

// Works on unknowns scaled by the root of the diagonal, which keeps intervals intervals.
class Proportioning
{
public:
  Proportioning(const BoundedQuadratic &q, const std::vector<double> &x0, const std::vector<double> &x)
      : q_(q), n_(x0.size()), scale_(n_), least_(n_), most_(n_), x0_(n_), x_(n_), work_(n_), ap_(n_), free_(n_),
        chopped_(n_)
  {
    for (std::size_t i = 0; i < n_; ++i)
    {
      scale_[i] = 1.0 / std::sqrt(q.diagonal[i]);
      least_[i] = q.least[i] / scale_[i];
      most_[i] = q.most[i] / scale_[i];
      x0_[i] = x0[i] / scale_[i];
      x_[i] = std::clamp(x[i] / scale_[i], least_[i], most_[i]);
    }
    step_ = 1.0 / largestEigenvalue();
  }

  BoundedQuadraticStats run(double tolerance, int mostProducts)
  {
    const double goal = larger(roundingAtStart(), tolerance * farthestAtStart());
    renewGradient();
    std::vector<double> p = free_;
    bool sound = std::isfinite(goal);
    while (sound && farthest() > goal && stats_.products < mostProducts)
    {
      sound = dot(chopped_, chopped_) <= reducedDotFree() ? conjugateStep(p) : leaveBounds(p);
      sound = sound && std::isfinite(farthest());
    }
    if (!sound || !std::isfinite(farthest()))
    {
      stats_.status = BoundedQuadraticStatus::Broken;
    }
    else if (farthest() <= goal)
    {
      stats_.status = BoundedQuadraticStatus::Converged;
    }
    return stats_;
  }

  void result(std::vector<double> &x) const
  {
    for (std::size_t i = 0; i < n_; ++i)
    {
      x[i] = std::clamp(x_[i] * scale_[i], q_.least[i], q_.most[i]);
    }
  }

private:
  template <class One> void each(const One &one)
  {
    team_.each(n_,
               [&](std::size_t begin, std::size_t end)
               {
                 for (std::size_t i = begin; i < end; ++i)
                 {
                   one(i);
                 }
               });
  }

  template <class Term> double sum(const Term &term) const
  {
    return team_.sum(n_,
                     [&](std::size_t begin, std::size_t end)
                     {
                       double out = 0.0;
                       for (std::size_t i = begin; i < end; ++i)
                       {
                         out += term(i);
                       }
                       return out;
                     });
  }

  template <class Term> double largest(const Term &term) const
  {
    return team_.largest(n_,
                         [&](std::size_t begin, std::size_t end)
                         {
                           double out = 0.0;
                           for (std::size_t i = begin; i < end; ++i)
                           {
                             out = larger(out, term(i));
                           }
                           return out;
                         });
  }

  double dot(const std::vector<double> &a, const std::vector<double> &b) const
  {
    return sum([&](std::size_t i) { return a[i] * b[i]; });
  }

  void product(const std::vector<double> &in, std::vector<double> &out)
  {
    each([&](std::size_t i) { work_[i] = in[i] * scale_[i]; });
    q_.apply(work_, out);
    each([&](std::size_t i) { out[i] *= scale_[i]; });
    ++stats_.products;
  }

  // Power method. A tenth on top, for it comes from below.
  double largestEigenvalue()
  {
    std::vector<double> v(n_);
    for (std::size_t i = 0; i < n_; ++i)
    {
      v[i] = i % 2 == 0 ? 1.0 : -0.5;
    }
    double value = 1.0;
    for (int k = 0; k < 20; ++k)
    {
      product(v, ap_);
      value = std::sqrt(dot(ap_, ap_) / std::max(dot(v, v), std::numeric_limits<double>::min()));
      const double by =
          1.0 / std::max(largest([&](std::size_t i) { return std::abs(ap_[i]); }), std::numeric_limits<double>::min());
      std::transform(ap_.begin(), ap_.end(), v.begin(), [&](double a) { return a * by; });
    }
    return 1.1 * std::max(value, 1.0);
  }

  // How far one unknown alone would go, in its own unit. An unknown has a free or a chopped gradient, not both.
  [[nodiscard]] double farthest() const
  {
    return largest([&](std::size_t i) { return std::abs(free_[i] + chopped_[i]) * scale_[i]; });
  }

  // Steps below this are noise in x - x0.
  [[nodiscard]] double roundingAtStart() const
  {
    constexpr double kShare = 1e-13; // some hundreds of units in the last place, for sums over a row of H
    double most = 0.0;
    for (std::size_t i = 0; i < n_; ++i)
    {
      const double brought = std::clamp(x0_[i], least_[i], most_[i]);
      most = std::max(most, std::max(std::abs(x0_[i]), std::abs(brought)) * scale_[i]);
    }
    return kShare * most;
  }

  double farthestAtStart()
  {
    const std::vector<double> x = x_;
    for (std::size_t i = 0; i < n_; ++i)
    {
      x_[i] = std::clamp(x0_[i], least_[i], most_[i]);
    }
    renewGradient();
    const double out = farthest();
    x_ = x;
    return out;
  }

  void renewGradient()
  {
    std::vector<double> d(n_);
    std::transform(x_.begin(), x_.end(), x0_.begin(), d.begin(), std::minus<>());
    product(d, g_);
    split();
  }

  void split()
  {
    each([&](std::size_t i) { splitOne(i); });
  }

  void splitOne(std::size_t i)
  {
    const bool low = x_[i] <= least_[i];
    const bool high = x_[i] >= most_[i];
    free_[i] = low || high ? 0.0 : g_[i];
    chopped_[i] = low && high ? 0.0 : (low ? std::min(g_[i], 0.0) : (high ? std::max(g_[i], 0.0) : 0.0));
  }

  // The part of the free gradient that a projected step can still use.
  [[nodiscard]] double reducedDotFree() const
  {
    return sum(
        [&](std::size_t i)
        {
          const double room = free_[i] > 0.0 ? (x_[i] - least_[i]) / step_ : (x_[i] - most_[i]) / step_;
          const double reduced = free_[i] > 0.0 ? std::min(room, free_[i]) : std::max(room, free_[i]);
          return free_[i] != 0.0 ? reduced * free_[i] : 0.0;
        });
  }

  // How far x may go along -p.
  [[nodiscard]] double roomAlong(const std::vector<double> &p) const
  {
    const double most = largest(
        [&](std::size_t i)
        {
          const double room = p[i] > 0.0 ? x_[i] - least_[i] : x_[i] - most_[i];
          return p[i] != 0.0 ? p[i] / room : 0.0; // infinite without room
        });
    return 1.0 / most;
  }

  void move(const std::vector<double> &p, double by)
  {
    each(
        [&](std::size_t i)
        {
          x_[i] = std::clamp(x_[i] - by * p[i], least_[i], most_[i]);
          g_[i] -= by * ap_[i];
          splitOne(i);
        });
  }

  // Both steps are false if H has no positive curvature along the step: it is not what the caller said.
  bool conjugateStep(std::vector<double> &p)
  {
    product(p, ap_);
    const double curvature = dot(p, ap_);
    if (!(curvature > 0.0))
    {
      return false;
    }
    const double wanted = dot(g_, p) / curvature;
    const double room = roomAlong(p);
    if (wanted <= room)
    {
      move(p, wanted);
      const double turn = dot(free_, ap_) / curvature;
      each([&](std::size_t i) { p[i] = free_[i] - turn * p[i]; });
      return true;
    }
    move(p, room);
    for (std::size_t i = 0; i < n_; ++i)
    {
      x_[i] = std::clamp(x_[i] - step_ * free_[i], least_[i], most_[i]);
    }
    renewGradient();
    p = free_;
    return true;
  }

  bool leaveBounds(std::vector<double> &p)
  {
    const std::vector<double> d = chopped_;
    product(d, ap_);
    const double curvature = dot(d, ap_);
    if (!(curvature > 0.0))
    {
      return false;
    }
    move(d, std::min(dot(g_, d) / curvature, roomAlong(d)));
    p = free_;
    return true;
  }

  const BoundedQuadratic &q_;
  std::size_t n_;
  std::vector<double> scale_;
  std::vector<double> least_;
  std::vector<double> most_;
  std::vector<double> x0_;
  std::vector<double> x_;
  std::vector<double> g_;
  std::vector<double> work_;
  std::vector<double> ap_;
  std::vector<double> free_;
  std::vector<double> chopped_;
  double step_ = 1.0;
  BoundedQuadraticStats stats_;
  mutable WorkerTeam team_;
};

} // namespace

BoundedQuadraticStats solveBoundedQuadratic(const BoundedQuadratic &q, const std::vector<double> &x0, double tolerance,
                                            int mostProducts, std::vector<double> &x)
{
  if (!usable(q, x0, x))
  {
    return {0, BoundedQuadraticStatus::BadInput};
  }
  if (inside(q, x0))
  {
    x = x0;
    return {0, BoundedQuadraticStatus::Converged};
  }
  Proportioning run(q, x0, x);
  const BoundedQuadraticStats stats = run.run(tolerance, mostProducts);
  if (stats.converged())
  {
    run.result(x);
  }
  return stats;
}

} // namespace leadline
