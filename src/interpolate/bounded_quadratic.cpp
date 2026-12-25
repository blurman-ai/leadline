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

double dot(const std::vector<double> &a, const std::vector<double> &b)
{
  double sum = 0.0;
  for (std::size_t i = 0; i < a.size(); ++i)
  {
    sum += a[i] * b[i];
  }
  return sum;
}

double largest(const std::vector<double> &v)
{
  double most = 0.0;
  for (const double x : v)
  {
    most = std::max(most, std::abs(x));
  }
  return most;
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
    const double goal = tolerance * farthestAtStart();
    renewGradient();
    std::vector<double> p = free_;
    while (stats_.products < mostProducts)
    {
      if (farthest() <= goal)
      {
        stats_.converged = true;
        break;
      }
      if (dot(chopped_, chopped_) <= reducedDotFree())
      {
        conjugateStep(p);
      }
      else
      {
        leaveBounds(p);
      }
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
  void product(const std::vector<double> &in, std::vector<double> &out)
  {
    for (std::size_t i = 0; i < n_; ++i)
    {
      work_[i] = in[i] * scale_[i];
    }
    q_.apply(work_, out);
    for (std::size_t i = 0; i < n_; ++i)
    {
      out[i] *= scale_[i];
    }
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
      const double by = 1.0 / std::max(largest(ap_), std::numeric_limits<double>::min());
      std::transform(ap_.begin(), ap_.end(), v.begin(), [&](double a) { return a * by; });
    }
    return 1.1 * std::max(value, 1.0);
  }

  // How far one unknown alone would go, in its own unit.
  [[nodiscard]] double farthest(const std::vector<double> &gradient) const
  {
    double most = 0.0;
    for (std::size_t i = 0; i < n_; ++i)
    {
      most = std::max(most, std::abs(gradient[i]) * scale_[i]);
    }
    return most;
  }

  [[nodiscard]] double farthest() const { return std::max(farthest(free_), farthest(chopped_)); }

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
    for (std::size_t i = 0; i < n_; ++i)
    {
      const bool low = x_[i] <= least_[i];
      const bool high = x_[i] >= most_[i];
      free_[i] = low || high ? 0.0 : g_[i];
      chopped_[i] = low && high ? 0.0 : (low ? std::min(g_[i], 0.0) : (high ? std::max(g_[i], 0.0) : 0.0));
    }
  }

  // The part of the free gradient that a projected step can still use.
  [[nodiscard]] double reducedDotFree() const
  {
    double sum = 0.0;
    for (std::size_t i = 0; i < n_; ++i)
    {
      const double room = free_[i] > 0.0 ? (x_[i] - least_[i]) / step_ : (x_[i] - most_[i]) / step_;
      const double reduced = free_[i] > 0.0 ? std::min(room, free_[i]) : std::max(room, free_[i]);
      sum += free_[i] != 0.0 ? reduced * free_[i] : 0.0;
    }
    return sum;
  }

  [[nodiscard]] double roomAlong(const std::vector<double> &p) const
  {
    double room = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < n_; ++i)
    {
      if (p[i] != 0.0)
      {
        room = std::min(room, (x_[i] - (p[i] > 0.0 ? least_[i] : most_[i])) / p[i]);
      }
    }
    return room;
  }

  void move(const std::vector<double> &p, double by)
  {
    for (std::size_t i = 0; i < n_; ++i)
    {
      x_[i] = std::clamp(x_[i] - by * p[i], least_[i], most_[i]);
      g_[i] -= by * ap_[i];
    }
    split();
  }

  void conjugateStep(std::vector<double> &p)
  {
    product(p, ap_);
    const double curvature = dot(p, ap_);
    const double wanted = dot(g_, p) / curvature;
    const double room = roomAlong(p);
    if (wanted <= room)
    {
      move(p, wanted);
      const double turn = dot(free_, ap_) / curvature;
      std::transform(free_.begin(), free_.end(), p.begin(), p.begin(),
                     [&](double f, double d) { return f - turn * d; });
      return;
    }
    move(p, room);
    for (std::size_t i = 0; i < n_; ++i)
    {
      x_[i] = std::clamp(x_[i] - step_ * free_[i], least_[i], most_[i]);
    }
    renewGradient();
    p = free_;
  }

  void leaveBounds(std::vector<double> &p)
  {
    const std::vector<double> d = chopped_;
    product(d, ap_);
    move(d, std::min(dot(g_, d) / dot(d, ap_), roomAlong(d)));
    p = free_;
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
};

} // namespace

BoundedQuadraticStats solveBoundedQuadratic(const BoundedQuadratic &q, const std::vector<double> &x0, double tolerance,
                                            int mostProducts, std::vector<double> &x)
{
  Proportioning run(q, x0, x);
  const BoundedQuadraticStats stats = run.run(tolerance, mostProducts);
  run.result(x);
  return stats;
}

} // namespace leadline
