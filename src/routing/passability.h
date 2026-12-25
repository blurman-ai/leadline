#pragma once

// Stage-5a passability appraisal over the product TIN (#173).
//
// ADVISORY RECONSTRUCTION FOR SIMULATION AND APPRAISAL — NEVER AUTHORITATIVE NAVIGATION DEPTH
//
// Per-face under-keel-clearance classification in the three comparison modes of BRIEF §6 Stage 5.
// Water faces only: land-mask faces and degenerate wall faces are always NoGo. No depth raster is
// built; every value is read on the TIN.

#include <vector>

#include "chart.h"
#include "dcel.h"
#include "densify.h"
#include "geomorph/channel_axes.h"
#include "quantizer.h"
#include "routing/passability_types.h"
#include "tin_field.h"

namespace leadline::routing
{

// The point/face rule. clearance < 0 is NoGo; otherwise confidence below lowConfCutoff is Caution
// and only both non-negative clearance and sufficient confidence is Go.
[[nodiscard]] PassabilityStatus classifyPassability(double effectiveDepthM, double confidence,
                                                    const PassabilityParams &params);

// One evaluated mode: the surface it was read on, the chart frame, and one appraisal per face.
struct PassabilityField
{
  AppraisalMode mode = AppraisalMode::Advisory;
  TinField tin;
  std::vector<bool> landMask; // index-aligned with tin faces; true = charted land
  Quantizer quant{1.0, 0.0, 0.0};
  Dcel dcel;
  std::vector<FacePassability> faces;
  // #242: source-evidence channel axes of the advisory surface build (#238); empty in other modes.
  std::vector<channels::ChannelAxis> channelAxes;
  const char *caveat = kAdvisoryCaveat;
};

// Evaluate a chart in one mode:
// - RawChart: the raw base CDT; a face centroid inside DEPARE takes the shallowest enclosing zmin;
// - Naive: the naive surface, face depth = minimum corner depth, confidence 1;
// - Advisory: the promoted default surface, face depth = minimum corner depth, confidence = the
//   minimum over the three corners and the centroid of both fields, DistanceConfidence (#173) and
//   ConfidenceField (#257). A face that is not green on the confidence map is never Go.
[[nodiscard]] PassabilityField appraiseChart(const SparseChart &chart, AppraisalMode mode,
                                             const PassabilityParams &params = {},
                                             const SurfaceParams &surfaceParams = {});

} // namespace leadline::routing
