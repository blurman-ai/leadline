#pragma once

namespace leadline
{

// Parameters of analytical seabed (ground truth). All values in meters, depth positive downward.
// Deterministic: same parameters -> same field (CLAUDE.md, determinism).
struct SeabedParams
{
  // Base slope: depth increases seaward (along y).
  double baseDepth = 5.0;   // depth at y = 0
  double slopePerY = 0.012; // depth increment per 1 m along y

  // Channel (thalweg) along curved centerline x = channelX0 + channelAmp*sin(channelWave*y).
  double channelDepth = 9.0; // channel depth relative to base
  double channelSigma = 38.0;
  double channelX0 = 520.0;
  double channelAmp = 120.0;
  double channelWave = 0.0055;

  // Bank (shoal): Gaussian mound, shallower seafloor.
  double bankHeight = 6.5;
  double bankSigma = 70.0;
  double bankX = 300.0;
  double bankY = 660.0;

  // Wall (quay): vertical depth discontinuity along line x = wallX over y-range.
  double wallX = 770.0;
  double wallY0 = 220.0;
  double wallY1 = 510.0;
  double wallStep = 7.0; // wall height (depth step)
};

// Seabed depth (m, positive downward) at world point (x, y).
double seabedDepth(const SeabedParams &p, double x, double y);

} // namespace leadline
