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

std::vector<IsoLevel> contourLevels(const TinField &tin, const std::vector<double> &levels);

} // namespace leadline
