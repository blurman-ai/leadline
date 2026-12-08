#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "interpolate/insert_scheduler.h"

namespace leadline
{

// Height-evidence counters of the ported sources (candidate lifetime is in SchedulerStats).

// Why the coarse-face source stopped before owning a face. CandidatePath means it reached the normal
// candidate construction path; whether insertion later fails is the scheduler audit's job.
enum class CoarseDiagnostic : std::uint8_t
{
  CandidatePath = 0,
  FlatFace,
  WithinLinkTarget,
  NoRungPair,
  NeedMeasureFailed,
  NoWidth,
  NotOversized
};

// Why the flat-ear source stopped before owning a face. CandidatePath means it reached height/bracket
// evaluation; exact height refusal, when any, is journaled as a scheduler RejectReason.
enum class EarDiagnostic : std::uint8_t
{
  CandidatePath = 0,
  NotFlatRung,
  NoPolarity,
  NeedMeasureFailed,
  NoScale
};

[[nodiscard]] const char *coarseDiagnosticName(CoarseDiagnostic outcome);
[[nodiscard]] const char *earDiagnosticName(EarDiagnostic outcome);

// Face-local explanation of the two evidence sources, used by fixture/evidence probes when no candidate
// appears. This is instrumentation over the same measurements, not a second scheduler.
struct FaceEvidenceDiagnostic
{
  Point centroid{};
  double depth = 0.0;
  double meanEdgeM = 0.0;
  bool flat = false;
  CoarseDiagnostic coarse = CoarseDiagnostic::CandidatePath;
  double coarseWidthM = 0.0;
  double coarseRatio = 0.0;
  int earRung = -1;
  bool earPolarity = false;
  EarDiagnostic ear = EarDiagnostic::CandidatePath;
  double earWidthM = 0.0;
  double earRatio = 0.0;
};

// One deterministic topology seed selected inside a closed blind contour ring. The point is an initial mesh-face
// centroid chosen only from chart geometry; its height is the shared closed-contour derivative continuation and is
// replaced by the product height solve in the registered canonical surface.
struct ClosedPocketSeed
{
  int lineIndex = -1;
  double level = 0.0;
  bool deeper = false;
  double exteriorSlope = 0.0;
  Point point{};
  double z = 0.0;
  double distanceToRingM = 0.0;
  double widthM = 0.0;
  double gapM = 0.0;
  double bracketLo = 0.0;
  double bracketHi = 0.0;
};

struct EvidenceStats
{
  int bracketViolations = 0; // raw strip-profile samples outside their bracket before the clamp (target 0)
  int depareClamped = 0;     // ear heights tightened by the containing DEPARE range
  int depareDisjoint = 0;    // DEPARE range disjoint from the strip bracket: the strip bracket stays
  int closedPocketRings = 0; // evidence-free closed rings eligible for topology bootstrap
  int closedPocketSeeds = 0; // deterministic interior seeds admitted as proposals
};

// The two ported evidence sources (#153): coarse faces (P1 height) and flat contour-bend ears (strip
// profile height). Shares the chart-side context — ladder, scales, soundings, DEPARE — between the
// sources and keeps their height-evidence counters.
class ChartEvidence
{
public:
  ChartEvidence(const SparseChart &chart, const CdtInput &in, const SchedulerParams &params);
  [[nodiscard]] std::vector<EvidenceSource> sources() const;
  [[nodiscard]] const EvidenceStats &stats() const;
  [[nodiscard]] FaceEvidenceDiagnostic diagnoseFace(const LiveCdt &tin, int face) const;
  [[nodiscard]] const std::vector<ClosedPocketSeed> &closedPocketSeeds() const;

  // Defined in .cpp: the shared chart-side context. Named by the local helpers there.
  struct State;

private:
  std::shared_ptr<State> state_;
};

} // namespace leadline
