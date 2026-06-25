#include <string>
#include <vector>

#include "test_harness.h"
#include "validate/geometry_profile.h"

using namespace leadline;

LL_TEST(profile_trough_is_channel_axis)
{
  const std::vector<double> z{-8, -9, -10, -9, -8};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::Trough);
  CHECK(d.centerRole == CenterRole::LocalMinimum);
  CHECK(d.spike == false);
}

LL_TEST(profile_monotonic_is_side_slope)
{
  const std::vector<double> z{-8, -9, -10, -11, -12};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::MonotonicSlope);
  CHECK(d.centerRole == CenterRole::SideSlope);
}

LL_TEST(profile_isolated_spike_up)
{
  const std::vector<double> z{0, 0, 5, 0, 0};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::IsolatedSpike);
  CHECK(d.centerRole == CenterRole::LocalMaximum);
  CHECK(d.spike == true);
}

LL_TEST(profile_isolated_spike_down)
{
  const std::vector<double> z{0, 0, -5, 0, 0};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::IsolatedSpike);
  CHECK(d.centerRole == CenterRole::LocalMinimum);
  CHECK(d.spike == true);
}

LL_TEST(profile_ridge)
{
  const std::vector<double> z{-12, -11, -10, -11, -12};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::Ridge);
  CHECK(d.centerRole == CenterRole::LocalMaximum);
}

LL_TEST(profile_flat)
{
  const std::vector<double> z{-10, -10, -10, -10, -10};
  const ProfileDescriptor d = classifyProfile(z);
  CHECK(d.shape == ProfileShape::Flat);
  CHECK(d.centerRole == CenterRole::Flat);
}

// P2 acceptance-blocker: the canonical CALIB profiles must classify as their known truth.
LL_TEST(profile_calibration_passes)
{
  CHECK(descriptorCalibrationPasses());
  CHECK(std::string(profileShapeName(ProfileShape::Trough)) == "trough");
  CHECK(std::string(centerRoleName(CenterRole::LocalMinimum)) == "local_minimum");
}
