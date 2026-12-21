#pragma once

// Shared vocabulary of the Stage-5 passability appraisal (#173).
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH
//
// The appraisal transfers the product ConfidenceField (#171/#208) into a three-state passability
// and is the only input of the face-dual route planner. It never asserts safe passage.

#include <cstdint>

namespace leadline::routing
{

inline constexpr const char *kAdvisoryCaveat =
    "ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH";

// Which surface the appraisal reads (BRIEF §6 Stage 5 three-mode comparison).
enum class AppraisalMode : std::uint8_t
{
  RawChart = 0, // conservative chart band: a DEPARE range is its shallow bound
  Naive = 1,    // plain P1 interpolation, no uncertainty awareness
  Advisory = 2  // promoted product surface plus ConfidenceField
};

// Order matters: a larger value is a more permissive appraisal.
enum class PassabilityStatus : std::uint8_t
{
  NoGo = 0,
  Caution = 1,
  Go = 2
};

// Vessel and uncertainty parameters of the passability rule: clearance = depth - draft - UKC.
struct PassabilityParams
{
  double draftM = 12.5;
  double ukcMarginM = 1.0;
  // In (0, 1]. Below it a non-negative clearance is Caution, never Go: low confidence is never
  // silently promoted to Go (BRIEF §0.5, #171).
  double lowConfCutoff = 0.55;
};

// One water face's appraisal in the selected mode. effectiveDepthM is the mode's safe-side depth.
struct FacePassability
{
  PassabilityStatus status = PassabilityStatus::NoGo;
  double effectiveDepthM = 0.0;
  double clearanceM = 0.0;
  double confidence = 1.0;
};

} // namespace leadline::routing
