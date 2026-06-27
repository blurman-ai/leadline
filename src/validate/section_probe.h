#pragma once

#include <vector>

#include "chart.h"
#include "point.h"

namespace leadline
{

// Trustworthiness of MEASUREMENT WINDOW of probe (#103/#104 R1) — NOT about seafloor shape. Says
// whether measured numbers are trustworthy at all: is patch mesh-covered, are dihedral angles
// measurable (not all sliver), are geo-sections taken. Shape judgment remains agent's
// (interpretation_status=agent_required).
enum class ProbeCoverage
{
  Full,    // window adequate: nearly all on-mesh, geo-sections present, edges mostly measurable
  Partial, // partial: some off-mesh / some edges sliver — numbers trustworthy with caveat
  Weak     // window inadequate: much off-mesh OR all edges sliver — don't claim shape from here
};

struct ProbeTrust
{
  int gridValid = 0;     // on-mesh grid nodes
  int gridTotal = 0;     // total nodes (kGridN*kGridN = 100)
  int measuredEdges = 0; // edges with real dihedral angle (= totalEdges - sliver)
  int totalEdges = 0;    // total edges of patch
  bool geoSectionsFull = false;
  ProbeCoverage coverage = ProbeCoverage::Weak;
};

// Pure, deterministic: from counters only. Thresholds — about WINDOW MEASURABILITY, not shape.
[[nodiscard]] ProbeTrust probeTrust(int gridValid, int gridTotal, int measuredEdges, int totalEdges,
                                    bool geoSectionsFull);

// Region around a probe centre, scaled to local source-data density (task #103). Lengths in GRID units.
struct ProbeRegion
{
  double charLen = 0.0; // characteristic length: s (contour mode) or d (fallback)
  double side = 0.0;    // window side = 4 * charLen
  bool contourMode = false;
  double sGrid = 0.0;  // length of nearest source-isobath segment
  double dGrid = 0.0;  // distance to nearest source datum
  double dcGrid = 0.0; // distance to nearest contour segment (large sentinel if no contours)
};

// s = length of nearest contour segment; d = distance to nearest source datum (contour vertex
// or Cartographic sounding; NeatlineSupport excluded — triangulation scaffolding, not data, 095).
// contourMode iff ANY source contour exists → side = 4*s; fallback side = 4*d used only
// on contour-free chart. Tie-break by iteration order (lowest index) → deterministic.
[[nodiscard]] ProbeRegion probeRegion(const SparseChart &chart, Point center);

// A regular n×n node grid of values (row-major j*n+i) with per-axis world coords — input to the normal.
struct GridView
{
  const std::vector<double> &z;
  const std::vector<char> &valid;
  int n;
  const std::vector<double> &wx;
  const std::vector<double> &wy;
};

// Central-difference gradient (and validity) at node (i,j) using actual node world spacing; one-sided
// at borders. ok=false if needed neighbor invalid. Pure — probe's normal estimate, testable.
struct Grad2
{
  bool ok = false;
  double gx = 0.0, gy = 0.0;
};

[[nodiscard]] Grad2 centralGradient(const GridView &v, int i, int j);

} // namespace leadline
