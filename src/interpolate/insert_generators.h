#pragma once

#include <memory>
#include <vector>

#include "cdt_input.h"
#include "chart.h"
#include "interpolate/insert_scheduler.h"

namespace leadline
{

// Height-evidence counters of the ported sources (candidate lifetime is in SchedulerStats).
struct EvidenceStats
{
  int bracketViolations = 0; // raw strip-profile samples outside their bracket before the clamp (target 0)
  int depareClamped = 0;     // ear heights tightened by the containing DEPARE range
  int depareDisjoint = 0;    // DEPARE range disjoint from the strip bracket: the strip bracket stays
};

// The two ported evidence sources (#153): coarse faces (P1 height) and flat contour-bend ears (strip
// profile height). Shares the chart-side context — ladder, scales, soundings, DEPARE — between the
// sources and keeps their height-evidence counters.
class ChartEvidence
{
public:
  ChartEvidence(const SparseChart &chart, const CdtInput &in, const SchedulerParams &params);
  [[nodiscard]] std::vector<EvidenceSource> sources() const;
  [[nodiscard]] EvidenceStats stats() const;

  // Defined in .cpp: the shared chart-side context. Named by the local helpers there.
  struct State;

private:
  std::shared_ptr<State> state_;
};

} // namespace leadline
