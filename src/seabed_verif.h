#pragma once

#include "chart.h"
#include "quantizer.h"
#include "truth_field.h"

namespace leadline
{

// Verification seabed v2 (author steer 2026-07-10): every feature is RECOVERABLE from chart
// information BY DESIGN, so a reconstruction that fails here indicts the algorithm, not the test.
// Sources: docs/refs/SYNTHETIC_FIXTURE_DESIGN_DIGEST.md.
// - Nearshore: Dean equilibrium profile h = deanA * y^(2/3) from the shoreline y=0 (Dean 1991;
//   Bruun 1954). The chart carries NO soundings shallower than nearshoreNoSoundingDepth — the
//   convex profile must be recovered from isobath spacing alone (the case-1 profile mechanism).
// - Dredged channel: trapezoid cut with a HORIZONTAL bed at projectDepth along a curved axis
//   (PIANC 121-2014; USACE EM 1110-2-1613 1V:3H side slopes; S-57 DRGARE = one maintained depth).
//   Bed depth is recoverable from the fairway axis soundings the fixture adds every
//   axisSoundingStep meters (real charts carry fairway soundings the same way).
// - One Gaussian shoal (bank) for feature variety, recoverable from its isobath ring + top sounding.
// Depth in meters, positive down. Deterministic: same params -> same field/chart.
struct VerifSeabedParams
{
  // Nearshore (Dean): depth = deanA * y^(2/3); sand-typical A (m^(1/3)).
  double deanA = 0.15;
  double nearshoreNoSoundingDepth = 5.0; // strip [0..this) keeps NO cartographic soundings

  // Dredged channel: flat bed at projectDepth (constant! horizontal), trapezoid cross-section.
  double projectDepth = 12.0;
  double bedHalfWidth = 40.0;
  double sideSlope = 1.0 / 3.0; // 1V:3H
  double channelX0 = 520.0;
  double channelAmp = 120.0;
  double channelWave = 0.0055;
  double axisSoundingStep = 100.0; // fairway soundings along the axis, first at step/2

  // Shoal (bank).
  double bankHeight = 4.0;
  double bankSigma = 70.0;
  double bankX = 250.0;
  double bankY = 700.0;
};

// Channel centerline x(y) — also the held-out truth axis for the thalweg промер.
[[nodiscard]] double verifChannelAxisX(const VerifSeabedParams &p, double y);

// Analytic depth at world (x, y).
[[nodiscard]] double verifSeabedDepth(const VerifSeabedParams &p, double x, double y);

// Sample the analytic field to a grid (held-out ground truth, never pipeline input).
[[nodiscard]] TruthField sampleVerifSeabed(const VerifSeabedParams &p, const GridSpec &spec);

// Fabricate the v2 chart: buildSparseChart(opts) + the two v2-specific sounding rules —
// drop cartographic soundings shallower than nearshoreNoSoundingDepth (the Dean strip stays
// empty; NeatlineSupport scaffolding is kept), then add fairway soundings along the channel
// axis. Fabrication of INPUT, free to shape (DECISIONS 2026-06-27); pipeline treats the result
// as immutable chart originals.
[[nodiscard]] SparseChart buildVerifChart(const TruthField &truth, const VerifSeabedParams &p, const Quantizer &quant,
                                          const ChartBuildOptions &opts);

} // namespace leadline
