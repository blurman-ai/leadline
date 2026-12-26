#pragma once

#include <vector>

#include "point.h"

namespace leadline
{

struct CdtInput;
struct ObjectSpacingField;
struct TinField;
class Quantizer;

// #288 M1/M2: free vertices whose spacing follows the charted data. Round a sounding with the distance `gap` to the
// nearest other charted object the cells are max(gap / cellsPerGap, kGrading * distance), out to the size of the wide
// gaps, which is a share of the local spacing of the soundings.
struct GradedMeshInput
{
  const CdtInput *base = nullptr;              // charted nodes and constraints
  const TinField *baseTin = nullptr;           // their triangulation
  const std::vector<bool> *land = nullptr;     // faces of baseTin that get no vertices
  const ObjectSpacingField *spacing = nullptr; // on the vertices of baseTin
  const Quantizer *quant = nullptr;
  double cellsPerGap = 10.0;
  int maxVertices = 0; // 0: as many as the charted objects ask for
};

struct GradedVertex
{
  Point pos;
  int baseFace = -1; // face of baseTin that holds it
};

// Rings round every sounding, then circumcentres of triangles that are too large for their place or too thin (Ruppert
// 1995; Shewchuk 2002), until none is left that a vertex can mend. Charted segments are never split. Deterministic.
[[nodiscard]] std::vector<GradedVertex> gradedMeshVertices(const GradedMeshInput &in);

} // namespace leadline
