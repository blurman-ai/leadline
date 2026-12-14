#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "interpolate/aniso_estimator.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4_mesh.h"
#include "tin_field.h"
#include "truth_field.h"

namespace leadline
{

struct WallField;

enum class Region
{
  Channel,
  Bank,
  Slope,
  Wall
};

struct ErrorStats
{
  double rmse = 0.0;
  double meanAbs = 0.0;
  double maxAbs = 0.0;
  int n = 0;
};

struct RegionReport
{
  Region region;
  ErrorStats naive;
  ErrorStats geomorph;
  double reductionPct = 0.0; // (rmse_naive − rmse_geomorph)/rmse_naive · 100
};

// Validation input (refs outlive call). Region mask taken from SeabedParams ONLY on
// this truth side; unreachable in geomorph/ and interpolate/ (truth is not input).
struct ValidationInput
{
  const TinField &tin;
  const Dcel &dcel;
  const AnisoField &af;
  const TruthField &truth;
  const Quantizer &quant;
  const SeabedParams &params;
  // Decimates truth node sampling (deterministic stride); 1 = all nodes. Affects only
  // metric sampling density, not sign/determinism. For cheap finiteness/determinism checks.
  int sampleStride = 1;
};

// World point region by analytical seabed parameters (truth-side).
[[nodiscard]] Region regionOf(const SeabedParams &p, double wx, double wy);

// Sample naive (P1) and geomorph (aniso) at each truth node inside hull; accumulate
// errors vs. truth by region -> RMSE/meanAbs/maxAbs + reductionPct. Deterministic.
[[nodiscard]] std::vector<RegionReport> regionReports(const ValidationInput &in);

// The headline measurement as ONE reusable eye (117): naive P1 and the REAL Stage-4 surface
// (geomorphDepthAt — wall-aware, unlike regionReports' raw-aniso read) sampled at every stride-th
// dense-truth node inside the hull. Regions from the DEFAULT analytic scene (SeabedParams{}),
// matching tools/headline_gate — a synthetic-truth eye only. Deterministic (hint face-walk).
struct RegionalSurfaceError
{
  std::array<ErrorStats, 4> naive{};    // index = size_t(Region)
  std::array<ErrorStats, 4> geomorph{}; // wall-aware Stage-4 read
};

[[nodiscard]] RegionalSurfaceError regionalSurfaceError(const Stage4Mesh &mesh, const WallField &wf,
                                                        const TruthField &truth, int sampleStride);

// One held-out cross-validation point on REAL chart: sounding excluded from input as
// independent truth + values of naive (P1) and geomorph (Stage-4) surfaces at same point.
// Truth-side (SeabedParams/regions) unavailable on real chart, so truth is the excluded
// sounding itself, comparison is point-by-point only.
struct HeldOutSample
{
  double truth = 0.0;
  double naive = 0.0;
  double geomorph = 0.0;
};

// Cross-validation summary: RMSE/meanAbs/maxAbs naive vs. geomorph + reductionPct over held-out points.
struct HeldOutReport
{
  ErrorStats naive;
  ErrorStats geomorph;
  double reductionPct = 0.0;
};

// Reduce held-out points to RMSE naive/geomorph + reductionPct. Pure metric over already
// sampled values (sampling/localization logic on tool side).
[[nodiscard]] HeldOutReport heldOutReport(const std::vector<HeldOutSample> &samples);

// Deterministic k-fold split of chart soundings for held-out CV (069): every k-th CARTOGRAPHIC
// sounding (sorted by position) held out; NeatlineSupport fixtures always stay input (095).
// Shared by tests (realCv) and the 117 lab's real-chart mode — one split, not two lookalikes.
struct SoundingSplit
{
  std::vector<Sounding> input;
  std::vector<Sounding> heldOut;
};

[[nodiscard]] SoundingSplit splitSoundingsFold(std::vector<Sounding> all, int k);

} // namespace leadline
