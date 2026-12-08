#pragma once

#include <cstdint>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// Derivative-continuation evidence for a closed single-rung contour pocket. `guided` and
// `targetDepth` are aligned with the augmented input nodes; entries before originalNodeCount and
// unguided free nodes are false/unused. Targets are depths in metres, before any power-space transform.
struct ClosedContourGuidance
{
  std::vector<bool> guided;
  std::vector<double> targetDepth;
  int pockets = 0;
  int nodes = 0;
};

// Shared derivative-continuation height used both as a soft tension target and as the initial height of a
// topology bootstrap seed. Positive slopeOut means the exterior gets deeper outward (shoal interior);
// negative means it gets shallower outward (depression interior).
[[nodiscard]] double closedContourContinuationDepth(double level, double slopeOut, double distanceInM, double radiusM);

enum class ClosedContourReject : std::uint8_t
{
  None = 0,
  TooShort,
  InteriorEvidence,
  InsufficientSlopeSamples,
  MixedSlopeSign,
  ZeroSlope,
  NoFreeNodes,
  DegenerateRadius
};

[[nodiscard]] const char *closedContourRejectName(ClosedContourReject reason);

struct ClosedContourRingDiagnostic
{
  double level = 0.0;
  int lineIndex = -1;
  int vertices = 0;
  std::int64_t centroidX = 0;
  std::int64_t centroidY = 0;
  double centroidWorldX = 0.0;
  double centroidWorldY = 0.0;
  int interiorSoundings = 0;
  int interiorContourVertices = 0;
  int slopeSamples = 0;
  int slopeSamplesNeeded = 0;
  int negativeSlopes = 0;
  int positiveSlopes = 0;
  double medianExteriorSlope = 0.0;
  int freeNodesInside = 0;
  int guidedNodes = 0;
  ClosedContourReject reject = ClosedContourReject::None;
};

struct ClosedContourDiagnostics
{
  ClosedContourGuidance guidance;
  std::vector<ClosedContourRingDiagnostic> rings;
};

// Detect closed contour rings whose immediate exterior P1 slope has one consistent sign and whose
// interior carries no chart sounding or deeper/shallower contour evidence. For such pockets continue
// that exterior derivative inward as a soft target; mixed-sign or evidence-bearing rings are rejected.
[[nodiscard]] ClosedContourGuidance detectClosedContourGuidance(const TinField &baseTin, const SparseChart &chart,
                                                                const Quantizer &q, const CdtInput &input,
                                                                int originalNodeCount);

// Same scan as detection, with one auditable row per closed contour ring: evidence counts, slope-vote
// counts, free-node membership, acceptance/rejection, and the ring centroid in grid and chart metres.
[[nodiscard]] ClosedContourDiagnostics diagnoseClosedContourGuidance(const TinField &baseTin, const SparseChart &chart,
                                                                     const Quantizer &q, const CdtInput &input,
                                                                     int originalNodeCount);

} // namespace leadline
