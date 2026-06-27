#pragma once

#include <vector>

#include "dcel.h"
#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Side-dependent depth of wall node (vertical fault, 054). Wall holds depth tight and tears
// it across: water (deep) side and back (shallow) carry DIFFERENT z. resolved=false → at one of the
// sides there is no non-wall data, fallback to single-z (= naive). Side source — chart geometry/depths
// (deeper = water), not heuristics (DECISIONS "054 vertical fault").
struct WallSideDepth
{
  int node = -1;
  double water = 0.0; // deep side
  double back = 0.0;  // shallow side
  bool resolved = false;
};

// For each wall node distribute non-wall neighbors of 1-ring to two sides of wall (sign of exact
// orient2d relative to wall-edge) and take nearest depth from each side; deeper = water.
// TIN unchanged (originals-exact). Deterministic (ties → smaller index).
[[nodiscard]] std::vector<WallSideDepth> wallSideDepths(const Dcel &dcel, const TinField &tin);

// Node-indexed side-dependent wall depth field for estimation (054 step 2). ref[v]>=0 → wall node with
// two sides; posZ/negZ — depth of nearest non-wall neighbor on side orient2d>0 / <0.
// ref[v]==-1 for non-wall and unresolved nodes (estimation falls back to naive).
struct WallField
{
  std::vector<int> ref;
  std::vector<double> posZ;
  std::vector<double> negZ;
};

[[nodiscard]] WallField buildWallField(const Dcel &dcel, const TinField &tin);

// Side-dependent P1-depth in face at point q: at wall-corners z substituted by geometric face side
// (posZ/negZ relative to line node→ref), non-wall/unresolved — tin.depth. Surface
// holds depth to wall and tears across; does not flow through wall; bracket within substituted
// corner z (P1 — convex combination); real soundings originals-exact.
[[nodiscard]] double wallBaryDepth(const TinField &tin, const WallField &wf, int face, Point q);

} // namespace leadline
