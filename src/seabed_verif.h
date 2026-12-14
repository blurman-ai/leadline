#pragma once

#include "chart_ops.h"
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
// - One Gaussian pit (hole) — the concave analog of the bank (author steer 2026-07-12: the chart
//   MUST carry pits, not only banks), dipping below the deepest rung so it is recoverable from a
//   closed 10 m ring + a bottom sounding deeper than any contour (the real-pit case HSS cannot reach).
// Depth in meters, positive down. Deterministic: same params -> same field/chart.
struct VerifSeabedParams
{
  // Coast (author steer 2026-07-12: "берег обязательно нужен, он почти на всех картах есть"). The
  // shoreline (0 m) sits at y = coastY; shoreward of it the terrain rises ABOVE datum (negative depth
  // = land, a gentle backshore at landSlope), so the chart carries a real coast — LNDARE land area +
  // COALNE coastline — like almost every real chart. Water features live seaward of coastY.
  double coastY = 70.0;    // across-shore position of the shoreline (0 m)
  double landSlope = 0.10; // land rises 1:landSlope shoreward of the shoreline (backshore)

  // Nearshore (Dean): depth = deanA * (y - coastY)^(2/3) seaward of the shoreline; sand-typical A.
  double deanA = 0.15;
  double nearshoreNoSoundingDepth = 5.0; // strip [coastY..) up to this depth keeps NO soundings

  // Offshore shelf break + upper slope (author steer 2026-07-12; grounded in OUR real US4 harbour
  // charts data/enc/US409860 + US456612: metric isobath suite 5/10/20/30/50 m, median depths
  // 26-46 m, and the deep contours BUNCHED on the slope). Without it the whole fixture is <18 m
  // ("очень полого"), so the chart carries only 3 shallow isobaths and no representative slope.
  // A tanh escarpment offshore of every shelf feature drops the floor from the ~13 m shelf to >50 m,
  // giving crowded 20/30/50 m isobaths and scattered slope soundings. Shelf features (bank, pit,
  // channel, Dean nearshore) sit shoreward of escarpY where the term ~ 0, so they are unchanged.
  double escarpDrop = 40.0; // total added depth on the deep terrace
  double escarpY = 850.0;   // across-shore centre of the break (all features are shoreward of it)
  double escarpW = 55.0;    // e-folding half-width; smaller -> steeper break -> tighter isobaths

  // Dredged channel: flat bed at projectDepth (constant! horizontal), trapezoid cross-section.
  double projectDepth = 12.0;
  double bedHalfWidth = 40.0;
  double sideSlope = 1.0 / 3.0; // 1V:3H
  double channelX0 = 520.0;
  double channelAmp = 120.0;
  double channelWave = 0.0055;
  double axisSoundingStep = 100.0; // fairway soundings along the axis, first at step/2

  // Shoal (bank): Gaussian mound, RAISES the floor (shallower). Recoverable from its 10 m isobath
  // ring + the top sounding.
  double bankHeight = 4.0;
  double bankSigma = 70.0;
  double bankX = 250.0;
  double bankY = 700.0;

  // Pit (hole): Gaussian depression, DEEPENS the floor — the concave analog of the bank (author
  // steer 2026-07-12: the verification chart must carry pits, not only banks). Placed in ~8 m Dean
  // water (y≈400) east of the channel so it dips BELOW the 10 m rung: recoverable from its closed
  // 10 m isobath ring + a bottom sounding that is DEEPER than any contour (the real-pit case that
  // punished HSS on held-out CV). Kept clear of the channel and the x=900 Dean-profile test column.
  double pitDepth = 5.0;
  double pitSigma = 40.0;
  double pitX = 780.0;
  double pitY = 400.0;

  // Slope-truth soundings (regression case for open-slope depth broadcast, the GR4APP12 setup): a
  // column of ACCURATE mid-slope soundings at exact truth depth along a feature-free stretch of the
  // Dean shelf. The Dean profile is concave, so a mid-strip sounding is DEEPER than the chord
  // interpolation between the bracketing contours — the same configuration in which Shepard-style
  // guidance manufactures a spurious pit on a monotone slope. Kept clear of the channel, the bank,
  // and the pit. slopeSoundingX <= 0 disables the column.
  double slopeSoundingX = 350.0;
  double slopeSoundingStep = 80.0;
  double slopeSoundingY0 = 250.0;
  double slopeSoundingY1 = 600.0;
};

// Channel centerline x(y) — also the held-out truth axis for the thalweg промер.
[[nodiscard]] double verifChannelAxisX(const VerifSeabedParams &p, double y);

// Dredged-cut depth at (x, y): projectDepth on the flat bed, rising 1V:3H up the trapezoid sides
// (going very negative far from the axis). The channel exists exactly where this WINS the max in
// verifSeabedDepth — which is the categorizer's channel predicate (src/validate/scoreboard.*).
[[nodiscard]] double verifChannelCutDepth(const VerifSeabedParams &p, double x, double y);

// Analytic depth at world (x, y).
[[nodiscard]] double verifSeabedDepth(const VerifSeabedParams &p, double x, double y);

// Sample the analytic field to a grid (held-out ground truth, never pipeline input).
[[nodiscard]] TruthField sampleVerifSeabed(const VerifSeabedParams &p, const GridSpec &spec);

// World-space pit footprint used by the chart fabrication rules (1.6 sigma, same footprint in which
// the fishnet fill is suppressed). Validation may use it to audit chart leakage; pipeline code must not.
[[nodiscard]] bool verifPitFootprintContains(const VerifSeabedParams &p, double x, double y);

// Fabricate the v2 chart: buildSparseChart(opts) + the two v2-specific sounding rules —
// drop cartographic soundings shallower than nearshoreNoSoundingDepth (the Dean strip stays
// empty; NeatlineSupport scaffolding is kept), then add fairway soundings along the channel
// axis. Fabrication of INPUT, free to shape (DECISIONS 2026-06-27); pipeline treats the result
// as immutable chart originals.
[[nodiscard]] SparseChart buildVerifChart(const TruthField &truth, const VerifSeabedParams &p, const Quantizer &quant,
                                          const ChartBuildOptions &opts);

// Blind-pit variant (#191): same fabricated chart and same hidden truth, but no cartographic
// sounding inside the pit footprint. The closed 10 m ring remains the only chart evidence of the
// depression. The recoverable fixture above is unchanged and keeps its bottom sounding.
[[nodiscard]] SparseChart buildBlindPitVerifChart(const TruthField &truth, const VerifSeabedParams &p,
                                                  const Quantizer &quant, const ChartBuildOptions &opts);

} // namespace leadline
