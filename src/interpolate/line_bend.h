#pragma once

#include <array>
#include <vector>

#include "cdt.h"

namespace leadline
{

// #316: how a charted line turns at each of its nodes, read at a distance. The sum of the two unit vectors from the
// node to the places `reachM` metres along the line on either side: nothing on a straight line, 2 sin(turn / 2) long
// and towards the inside of the bend elsewhere. The places lie on the sides and not only on the vertices, so more
// vertices on the same line give the same turn. The way stops at the end of a line and at a junction, and in a ring
// half way round. Zero at walls, at the end nodes of a line, at junctions and where `reachM` is not a finite length.
[[nodiscard]] std::vector<std::array<double, 2>> lineBends(const std::vector<std::array<double, 2>> &nodesM,
                                                           const std::vector<ConstraintSegment> &lines,
                                                           const std::vector<double> &reachM);

} // namespace leadline
