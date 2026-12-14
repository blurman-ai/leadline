#pragma once

#include <cstdint>
#include <map>
#include <utility>

#include "dcel.h"

namespace leadline
{

// End vertex of half-edge he (= origin of its next).
[[nodiscard]] int halfEdgeDest(const Dcel &dcel, int he);

// Apex (third vertex, opposite he) of he's triangular face = origin of next(next(he)).
[[nodiscard]] int apexOf(const Dcel &dcel, int he);

// Face across half-edge he accounting for walls: -1 if he is a wall (barrier) or hull boundary.
[[nodiscard]] int neighborFace(const Dcel &dcel, int he);

// Vertex lookup by exact integer coordinate (chart originals are never moved, so a chart point maps
// to at most one node). Shared by layers that bind chart geometry back to mesh nodes (viewer
// slope-lines, hLocal fill).
[[nodiscard]] std::map<std::pair<std::int64_t, std::int64_t>, int> vertexIndex(const Dcel &dcel);

} // namespace leadline
