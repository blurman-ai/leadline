#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "interpolate/hormann_profile.h"
#include "interpolate/insert_scheduler.h"
#include "quantizer.h"

namespace leadline
{

// Sounding-calibrated Dean power profile of one strip (shared by the scheduler and measurement probes).
struct PowerSample
{
  double wx = 0.0;
  double wy = 0.0;
  double logP = 0.0;
  double u = 0.0; // observed normalized cross-strip position
  double t = 0.0; // observed normalized depth in the same strip
};

struct StripPowerCal
{
  double medianLogP = 0.0;
  std::vector<PowerSample> samples;
};

[[nodiscard]] double worldStripU(const LevelLines &ll, int i1, int i2, const Point &p, const Quantizer &q);
[[nodiscard]] std::vector<StripPowerCal> buildPowerCal(const SparseChart &chart, const LevelLines &ll,
                                                       const Quantizer &q);
[[nodiscard]] double localPowerAt(const StripPowerCal &cal, double wx, double wy, double widthM);

// Query context of one point in one strip. Width and sounding spacing are chart-scale inputs of the
// local support radius; levels normalize the power-profile height back to metres.
struct StripPowerQuery
{
  double wx = 0.0;
  double wy = 0.0;
  double u = 0.0;
  double widthM = 0.0;
  double sndSpacingM = 0.0;
  double l1 = 0.0;
  double l2 = 0.0;
};

struct StripWarpResult
{
  double power = 1.0; // locally calibrated Dean exponent of the unwarped base profile
  double r = 0.0;     // warped base-profile coordinate at the query point
  double z = 0.0;     // resulting height in metres
  int controls = 0;   // local evidence controls admitted into the monotone warp
  int conflicts = 0;  // controls rejected because they violated monotone ordering
  bool warped = false;
};

// Experimental #195 positional warp: piecewise-linear monotone remap r(u) through nearby sounding
// evidence positions, evaluated through the same Dean power profile. A sounding supplies the position
// at which its own isobath crosses the strip coordinate; it never pulls neighbouring depths radially.
[[nodiscard]] StripWarpResult stripPowerWarpAt(const StripPowerCal &cal, const StripPowerQuery &query,
                                               const SchedulerParams &params);

// Height-evidence counters of the ported sources (candidate lifetime is in SchedulerStats).

// Why the coarse-face source stopped before owning a face. CandidatePath means it reached the normal
// candidate construction path; whether insertion later fails is the scheduler audit's job.
enum class CoarseDiagnostic : std::uint8_t
{
  CandidatePath = 0,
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
