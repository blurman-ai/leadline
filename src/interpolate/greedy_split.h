#pragma once

#include "cdt_input.h"
#include "quantizer.h"
#include "tin_field.h"

namespace leadline
{

// Greedy free-edge split densification with immediate local relaxation (#152). This is a TIN
// topology+height operator, not a display smoother: original chart vertices are pinned, constraints
// are never flipped, inserted vertices are free Steiner nodes appended to the input, and every height
// stays inside the local endpoint bracket established at insertion.
//
// Selected mechanism (backlog/glm/greedy_edge_split/REPORT.md): free interior edges are ordered by
// unnormalized kink energy tau = |dz| * max(0, phi); the best edge is split at its snapped integer
// midpoint with edge-linear P1 height; the new vertex immediately runs tethered z descent; only
// sliver-repairing local flips are allowed. Insertion is kept only when its measured energy gain is
// larger than the point cost. Failed ablations (xy moves, hinge placement, queue-order modes, batch
// insertion, no-z/no-flip switches) intentionally have no representation here.
struct GreedySplitParams
{
  int insertionBudget = 1024;         // hard cap on kept inserted vertices
  double pointCost = 0.0;             // absolute energy cost per kept vertex (EU units)
  double relativePointCost = 0.1;     // dimensionless cost: U * EU0 / freeEdges per kept vertex
  double priorSigma = 0.05;           // dimensionless tether std as a fraction of the local bracket span
  double maxPriorShiftFraction = 1.0; // hard |z - P1 prior| bound as a fraction of the bracket span
};

struct GreedySplitStats
{
  int kept = 0;
  int rejected = 0;
  int invalid = 0;
  int attempts = 0;
  int zMoves = 0;
  int flips = 0;
  int bracketViolations = 0;
  int originalsMoved = 0;
  int invertedTriangles = 0;
  int topologyViolations = 0;
  double energyBefore = 0.0;
  double energyAfter = 0.0;
  double seconds = 0.0;
};

struct GreedySplitResult
{
  TinField tin;   // authoritative mutated triangulation (flips are topology, not a rebuildable CDT)
  CdtInput input; // original input + appended free Steiner nodes/depths; provenance tail after count
  GreedySplitStats stats;
  int originalNodeCount = 0;
};

// Run the operator over a complete TIN. `tin.depth` is the authoritative height array; `in` supplies
// provenance, constraints, and the appendable node arrays. The returned triangulation is authoritative:
// callers must not rebuild it with delaunayConstrained, because accepted sliver-repair flips are part
// of the result. frozenFaces optionally marks faces whose incident edges are excluded (used only by
// cropped diagnostic patches); empty means no frozen interior layer.
[[nodiscard]] GreedySplitResult greedySplitDensify(const TinField &tin, const CdtInput &in, const Quantizer &quant,
                                                   const GreedySplitParams &params = {},
                                                   const std::vector<unsigned char> &frozenFaces = {});

// Unnormalized free-edge kink energy EU of a complete TIN. Exposed for tests and measurement tools;
// it is not an interpolation entry point.
[[nodiscard]] double greedySplitEnergy(const TinField &tin, const Quantizer &quant);

} // namespace leadline
