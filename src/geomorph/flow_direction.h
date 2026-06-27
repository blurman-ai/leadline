#pragma once

#include <optional>
#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Flow direction on TIN face: unit antigradient of P1 plane in plan (downslope = toward
// GREATER depth, water flows down) + slope magnitude. isFlat — nearly horizontal face (no direction).
// Source: gradient-of-plane (Tarboton 1997, per-facet slope vector; spec §4.2), computed OVER TIN face.
struct FaceFlow
{
  int face = -1;
  double dirX = 0.0; // unit flow vector in plan (downslope), (0,0) if isFlat
  double dirY = 0.0;
  double slope = 0.0; // |grad depth| = sqrt(dzdx²+dzdy²)
  bool isFlat = false;
};

// Flow direction of one face (reuses per-face depth gradient from 024 faceSlope).
[[nodiscard]] FaceFlow faceFlowDirection(const TinField &tin, int face);

// Same for all faces (one O(F) pass; index = FaceId).
[[nodiscard]] std::vector<FaceFlow> faceFlowDirections(const TinField &tin);

// Half-edge of face through which antigradient exits (downstream edge): the one whose OUTWARD normal is most
// aligned with flow (outward side determined by EXACT orient2d on face vertices, not float). nullopt:
// face flat/pit (flow does not exit any edge) OR exit through WALL/hull boundary (barrier).
[[nodiscard]] std::optional<int> downstreamEdge(const TinField &tin, const Dcel &dcel, int face);

} // namespace leadline
