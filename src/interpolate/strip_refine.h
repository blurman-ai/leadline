#pragma once

#include "cdt_input.h"
#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Strip-aware TIN densification (#146). Unlike refine() (centroid + barycentric P1, which leaves the
// surface unchanged and skips flat faces), this operator densifies the STRIP between two charted
// isobath rungs (L1, L2):
// - flat contour-bend "ears" (L1-L1-L1 faces on headlands/embayments) get an interior Steiner point so
//   the surface bends into the bend instead of bridging flat across it; polarity (toward which
//   neighbour rung the pocket opens) is read from the depths across the pocket's FREE edges — a closed
//   single-rung pocket or a missing neighbour rung is skipped (unbracketed);
// - coarse spanning faces (corners on exactly two ADJACENT ladder rungs) whose mean edge exceeds the
//   span threshold are subdivided.
// Height of every inserted vertex comes from the Hormann strip distance profile between L1 and L2
// (hormann_profile), NOT from the containing face's barycentric depths, and is clamped strictly inside
// (L1, L2) — so bracketViolations stays 0 and extracted intermediate isobaths slice cleanly.
// Inserted vertices are FREE Steiner points appended to CdtInput::nodes + depth (never constraints);
// originals keep exact coordinates and depths; appended coordinates are integer grid points.
// Determinism: faces traversed by index, dedup by exact node key, spacing via a map-keyed bucket grid,
// fixed pass count with a zero-accepted stop rule; same input + flags -> identical node set and depths.

struct StripRefineParams
{
  int maxPasses = 2;
  double minSpacingM = 0.0; // 0 -> 0.15 x local strip width, capped at 0.4 x median contour link
  double maxSpanM = 0.0;    // 0 -> 0.25 x median contour link (world metres)
  bool useC1 = false;       // force Hormann eq. 4 on boundary/2-rung strips too (interior strips auto-use C1)
};

struct StripRefineStats
{
  int inserted = 0;
  int rejected = 0;
  int bracketViolations = 0; // raw profile samples outside [L1, L2] before clamping (target 0)
  int flatBefore = 0;
  int flatAfter = 0;
  int passes = 0;
};

struct StripRefineResult
{
  TinField tin;   // refined TIN
  CdtInput input; // original input + appended Steiner nodes/depths (constraints untouched)
  StripRefineStats stats;
  int originalNodeCount = 0; // provenance (#115): nodes [0, count) are source chart vertices (pinned,
                             // see strip_relax.h), the tail is Inserted Steiner nodes. The append-only
                             // node order keeps this valid through rebuilds.
};

// Refine the TIN against the chart's isobath ladder. in must align with tin by node index (as from
// cdtInputFromChart -> delaunayConstrained -> buildTinField). Deterministic.
[[nodiscard]] StripRefineResult stripRefine(const TinField &tin, const CdtInput &in, const SparseChart &chart,
                                            const StripRefineParams &params = {});

} // namespace leadline
