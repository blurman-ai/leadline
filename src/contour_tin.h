#pragma once

#include <vector>

#include "tin_field.h"

namespace leadline
{

// Isobath segment: endpoints are GRID coordinates in double (output geometry, NOT TIN vertex and does NOT
// snap to integer grid). face — source face index (for bracket invariant).
struct IsoSeg
{
  double ax;
  double ay;
  double bx;
  double by;
  int face;
  // Product confidence attributes (#171). hasConfidence is explicit state: writers must not silently
  // invent 1.0 for geometry that never went through the confidence model.
  double meanConfidence = 0.0;
  double minConfidence = 0.0;
  bool hasConfidence = false;
};

// Isobath at one level: unstitched segments (contract like contour_extract — no stitching in v1).
struct IsoLevel
{
  double level;
  std::vector<IsoSeg> segs;
};

// Face-marching over TIN: on each face, level crosses exactly 2 straddling edges → one
// segment (P1-linear depth). Walls are barriers by construction (per-face cut). See DECISIONS.
IsoLevel contourLevel(const TinField &tin, double level);

// Masked variant: faces with skipFace[f] == true produce no segment. Used to keep underwater
// isobaths off charted LNDARE land (see land_mask.h). Empty mask = no filtering.
IsoLevel contourLevel(const TinField &tin, double level, const std::vector<bool> &skipFace);

// Exact-level probe (#156 phase 0): the ordinary strict-straddle walk plus mesh edges whose two
// endpoints both sit exactly on `level`. On a piecewise-linear triangle such an edge IS the
// horizontal-plane intersection when the third corner is off the level (Peucker 1978 face
// intersection; degeneracy background: Edelsbrunner-Mucke Simulation of Simplicity 1990). Edges of
// wholly level faces are skipped: a level plateau has no unique interior line, only a boundary.
// Emitted once per mesh edge. Bench/probe surface only until the phase-0 measurement decides.
[[nodiscard]] IsoLevel contourLevelExactEdges(const TinField &tin, double level);

std::vector<IsoLevel> contourLevels(const TinField &tin, const std::vector<double> &levels);

} // namespace leadline
