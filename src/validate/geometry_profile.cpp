#include "validate/geometry_profile.h"

#include <algorithm>
#include <cmath>

namespace leadline
{

namespace
{

constexpr double kFlatEps = 1e-6; // total z range below this = flat profile

bool isMonotonic(const std::vector<double> &z)
{
  bool inc = true;
  bool dec = true;
  for (std::size_t i = 1; i < z.size(); ++i)
  {
    if (z[i] < z[i - 1])
    {
      inc = false;
    }
    if (z[i] > z[i - 1])
    {
      dec = false;
    }
  }
  return inc || dec;
}

// Centre deviates sharply from both immediate neighbours while the two ends stay close together.
bool isSharpSpike(const std::vector<double> &z, double range)
{
  const std::size_t c = z.size() / 2;
  const double leftJump = std::fabs(z[c] - z[c - 1]);
  const double rightJump = std::fabs(z[c] - z[c + 1]);
  const double endSpread = std::fabs(z.front() - z.back());
  return leftJump > 0.5 * range && rightJump > 0.5 * range && endSpread < 0.25 * range;
}

// Classify a non-flat, non-monotonic profile from its centre relative to the global min/max.
ProfileDescriptor classifyNonMonotonic(const std::vector<double> &z, double lo, double hi, double range)
{
  const double centre = z[z.size() / 2];
  if (isSharpSpike(z, range))
  {
    const CenterRole role = (centre >= hi) ? CenterRole::LocalMaximum : CenterRole::LocalMinimum;
    return {ProfileShape::IsolatedSpike, role, true};
  }
  if (centre <= lo)
  {
    return {ProfileShape::Trough, CenterRole::LocalMinimum, false};
  }
  if (centre >= hi)
  {
    return {ProfileShape::Ridge, CenterRole::LocalMaximum, false};
  }
  return {ProfileShape::OneSidedEdge, CenterRole::SideSlope, false};
}

} // namespace

const char *profileShapeName(ProfileShape s)
{
  switch (s)
  {
  case ProfileShape::Flat:
    return "flat";
  case ProfileShape::MonotonicSlope:
    return "monotonic_slope";
  case ProfileShape::Trough:
    return "trough";
  case ProfileShape::Ridge:
    return "ridge";
  case ProfileShape::IsolatedSpike:
    return "isolated_spike";
  case ProfileShape::OneSidedEdge:
    return "one_sided_edge";
  }
  return "unknown";
}

const char *centerRoleName(CenterRole r)
{
  switch (r)
  {
  case CenterRole::Flat:
    return "flat";
  case CenterRole::SideSlope:
    return "side_slope";
  case CenterRole::LocalMinimum:
    return "local_minimum";
  case CenterRole::LocalMaximum:
    return "local_maximum";
  }
  return "unknown";
}

ProfileDescriptor classifyProfile(const std::vector<double> &z)
{
  ProfileDescriptor d;
  if (z.size() < 3)
  {
    return d;
  }
  const double lo = *std::min_element(z.begin(), z.end());
  const double hi = *std::max_element(z.begin(), z.end());
  const double range = hi - lo;
  if (range < kFlatEps)
  {
    return d; // Flat / Flat
  }
  if (isMonotonic(z))
  {
    return {ProfileShape::MonotonicSlope, CenterRole::SideSlope, false};
  }
  return classifyNonMonotonic(z, lo, hi, range);
}

bool descriptorCalibrationPasses()
{
  struct Calib
  {
    std::vector<double> z;
    ProfileDescriptor expected;
  };
  const std::vector<Calib> calib = {
      {{-8, -9, -10, -9, -8}, {ProfileShape::Trough, CenterRole::LocalMinimum, false}},        // CALIB_CHANNEL axis
      {{-8, -9, -10, -11, -12}, {ProfileShape::MonotonicSlope, CenterRole::SideSlope, false}}, // CALIB_CHANNEL side
      {{0, 0, 5, 0, 0}, {ProfileShape::IsolatedSpike, CenterRole::LocalMaximum, true}}};       // CALIB_BANK_FRAME
  for (const Calib &k : calib)
  {
    const ProfileDescriptor d = classifyProfile(k.z);
    if (d.shape != k.expected.shape || d.centerRole != k.expected.centerRole || d.spike != k.expected.spike)
    {
      return false;
    }
  }
  return true;
}

std::vector<double> detrendProfile(const std::vector<double> &z)
{
  const std::size_t n = z.size();
  double a = 0.0;
  double b = 0.0;
  if (n >= 2)
  {
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
      const double xi = static_cast<double>(i);
      sx += xi;
      sy += z[i];
      sxx += xi * xi;
      sxy += xi * z[i];
    }
    const double denom = static_cast<double>(n) * sxx - sx * sx;
    if (std::fabs(denom) >= 1e-12)
    {
      a = (static_cast<double>(n) * sxy - sx * sy) / denom;
      b = (sy - a * sx) / static_cast<double>(n);
    }
  }
  std::vector<double> r(n);
  for (std::size_t i = 0; i < n; ++i)
  {
    r[i] = z[i] - (a * static_cast<double>(i) + b);
  }
  return r;
}

} // namespace leadline
