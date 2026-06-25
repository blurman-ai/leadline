#pragma once

#include <vector>

namespace leadline
{

// Shape of a 1-D z cross-section profile (across a feature).
enum class ProfileShape
{
  Flat,
  MonotonicSlope,
  Trough,
  Ridge,
  IsolatedSpike,
  OneSidedEdge
};

// Role of the profile centre relative to its neighbours.
enum class CenterRole
{
  Flat,
  SideSlope,
  LocalMinimum,
  LocalMaximum
};

[[nodiscard]] const char *profileShapeName(ProfileShape s);
[[nodiscard]] const char *centerRoleName(CenterRole r);

struct ProfileDescriptor
{
  ProfileShape shape = ProfileShape::Flat;
  CenterRole centerRole = CenterRole::Flat;
  bool spike = false;
};

// Classify a z profile (samples ordered along the cross-section, centre = middle sample).
// Pure summariser of the raw numbers — print it next to the raw profile (audit-first, P2).
[[nodiscard]] ProfileDescriptor classifyProfile(const std::vector<double> &z);

// Calibration (P2 acceptance-blocker): the descriptors must match analytically-known canonical
// profiles, otherwise the summariser is lying and the package must not be trusted. Returns true
// iff every CALIB case classifies as its known truth.
[[nodiscard]] bool descriptorCalibrationPasses();

// Remove the linear regional trend (least-squares line over sample index) from a profile. Classify
// the RESIDUAL when the cross-section sits on a sloping seabed — a feature then stands out as a
// trough/ridge instead of being masked by the background slope (residual-over-trend, cf. 089).
[[nodiscard]] std::vector<double> detrendProfile(const std::vector<double> &z);

} // namespace leadline
