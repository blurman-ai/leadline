#pragma once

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

// Detect closed contour rings whose immediate exterior P1 slope has one consistent sign and whose
// interior carries no chart sounding or deeper/shallower contour evidence. For such pockets continue
// that exterior derivative inward as a soft target; mixed-sign or evidence-bearing rings are rejected.
[[nodiscard]] ClosedContourGuidance detectClosedContourGuidance(const TinField &baseTin, const SparseChart &chart,
                                                                const Quantizer &q, const CdtInput &input,
                                                                int originalNodeCount);

} // namespace leadline
