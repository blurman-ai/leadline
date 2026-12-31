#pragma once

#include <array>
#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// The corners of the faces at one vertex, parted by the charted lines there, are its sectors; each has one slope.
struct SectorSlopes
{
  const TinField *tin = nullptr;
  const Dcel *dcel = nullptr;
  const std::vector<char> *flat = nullptr;  // by face: a plain triangle, such as land
  const std::vector<char> *hard = nullptr;  // by half-edge: parts the sectors
  const std::vector<int> *sector = nullptr; // by corner
};

// #317: on a charted isobath the depth is known, but nothing says that the bottom breaks there. Where one level line
// passes through a vertex with water on both sides, both sectors get one slope square to the line: that of a monotone
// cubic through the vertex (Fritsch & Butland 1984), and none if the bottom turns back at the line. Shores, quays, ends
// and junctions of lines stay as they are. Returns for every sector the one whose slope it now shares, or itself.
std::vector<int> joinSlopesAcrossLevelLines(const SectorSlopes &in, std::vector<std::array<double, 2>> &slope);

} // namespace leadline
