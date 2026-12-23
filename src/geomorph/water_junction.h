#pragma once

#include <vector>

#include "geomorph/water_mesh.h"
#include "geomorph/water_reach.h"

namespace leadline
{

// One triangulation of the shore as the reach search sees it.
struct OpenWater
{
  const WaterMesh *mesh = nullptr;
  const GridMetric *metric = nullptr;
  const std::vector<char> *open = nullptr; // per half-edge: free, and the water behind it is longer than wide
  double minElongation = 0.0;              // a piece of channel shorter than this times its width is no reach
};

// Triangles of an accepted reach and the sides at which it ends, -1 at a head.
struct ReachPlace
{
  int reach = -1;
  std::vector<int> faces;
  int nearSide = -1;
  int farSide = -1;
};

// The bank along a triangle side that the channel does not cross. A charted shore edge is the bank itself;
// behind a short cove the bank follows the shore around it; a side mouth is closed by the side.
void appendBank(const OpenWater &water, int he, std::vector<WaterReach::Edge> &out);

// Places where the ends of several reaches meet (#119). Water branches in a triangle that is open on three sides.
// Such a triangle belongs to a junction when all its sides but one lead to a reach or to another triangle of the
// junction; the last side is then shorter than the others together, so a junction is never wider than the reaches
// that meet in it and does not spread over open water. Two ends that touch, or an end at the side mouth of another
// reach, meet as well, with no water between them.
[[nodiscard]] std::vector<ReachJunction> findJunctions(const OpenWater &water, const std::vector<ReachPlace> &reaches);

} // namespace leadline
