#pragma once

#include <vector>

#include "dcel.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Why a traced slope-line stopped.
enum class SlopeLineEnd
{
  Arrived, // reached stopLevel — the deeper adjacent contour
  Barrier  // steepest descent could go no further (flat / pit / wall / hull / valley oscillation) —
           // do not fabricate past it
};

// A slope-line: the steepest-descent chain from a shallow point down to the deeper contour, traced
// TIN-native over the DCEL (SSSC = steepest-slope-segment chain, Ardiansyah-Yokoyama 2002 lineage;
// implemented via per-face antigradient + half-edge crossing, NO raster fill). pts = polyline (grid),
// ordered shallow→deep. This is the curved path underneath a step-2 correspondence.
struct SlopeLine
{
  std::vector<Point> pts;
  SlopeLineEnd end;
};

// Trace steepest descent from startPoint in startFace until the P1 depth reaches stopLevel or the flow
// can descend no further. Deterministic and terminating (each face is visited at most once); reuses
// downstreamEdge (exact-orient2d exit, wall/hull barrier-aware). Inserts nothing (that is task 090).
[[nodiscard]] SlopeLine traceSlopeLine(const TinField &tin, const Dcel &dcel, int startFace, Point startPoint,
                                       double stopLevel);

} // namespace leadline
