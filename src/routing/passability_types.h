#pragma once

// Shared vocabulary of the Stage-5 passability appraisal (#173).
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH
//
// The appraisal transfers the confidence field of #171 and #208 (DistanceConfidence) into a three-state passability
// and is the only input of the face-dual route planner. It never asserts safe passage.

#include <cstdint>

#include "advisory.h"

namespace leadline::routing
{

inline constexpr const char *kAdvisoryCaveat = kAdvisoryBanner;

// Which surface the appraisal reads (BRIEF §6 Stage 5 three-mode comparison).
enum class AppraisalMode : std::uint8_t
{
  RawChart = 0, // conservative chart band: a DEPARE range is its shallow bound
  Naive = 1,    // plain P1 interpolation, no uncertainty awareness
  Advisory = 2  // promoted product surface plus DistanceConfidence
};

// Order matters: a larger value is a more permissive appraisal.
enum class PassabilityStatus : std::uint8_t
{
  NoGo = 0,
  Caution = 1,
  Go = 2
};

// Vessel, water and uncertainty parameters of the passability rule:
// clearance = charted-datum depth + water level - draft - UKC (#309).
struct PassabilityParams
{
  double draftM = 12.5;
  double ukcMarginM = 1.0;
  // In (0, 1]. Below it a non-negative clearance is Caution, never Go: low confidence is never
  // silently promoted to Go (BRIEF §0.5, #171).
  double lowConfCutoff = 0.55;
  // Height of the water above chart datum, negative below it. The seabed and its confidence stay.
  double waterLevelM = 0.0;
};

[[nodiscard]] inline double clearanceAt(double depthM, const PassabilityParams &params)
{
  return depthM + params.waterLevelM - params.draftM - params.ukcMarginM;
}

// One face's appraisal in the selected mode. effectiveDepthM is the mode's safe-side depth at chart datum.
struct FacePassability
{
  bool water = false; // false: land or a degenerate wall face, NoGo at any water level
  PassabilityStatus status = PassabilityStatus::NoGo;
  double effectiveDepthM = 0.0;
  double clearanceM = 0.0;
  double confidence = 1.0;
};

} // namespace leadline::routing
