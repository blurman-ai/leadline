#pragma once

#include <vector>

#include "cdt.h"
#include "point.h"

namespace leadline
{

struct CdtInput;
struct TinField;
class Quantizer;

// A place where the form of the seabed bends, and the cell it asks for.
struct FinePlace
{
  Point at;
  double cellM = 0.0;
};

// #288: free vertices as dense as the soundings of the neighbourhood ask for, `cellsPerSpacing` to the spacing of them.
// A sounding is one vertex among the others: only the places in `fine` get smaller cells, which grow with the distance.
struct GradedMeshInput
{
  const CdtInput *base = nullptr;                // charted nodes and constraints
  const TinField *baseTin = nullptr;             // their triangulation
  const std::vector<bool> *land = nullptr;       // faces of baseTin that get no vertices
  const std::vector<double> *spacingM = nullptr; // of the soundings, at the vertices of baseTin
  const Quantizer *quant = nullptr;
  double cellsPerSpacing = 6.0;
  int maxVertices = 0; // 0: as many as the soundings ask for
  std::vector<FinePlace> fine = {};
};

struct GradedVertex
{
  Point pos;
  int baseFace = -1; // face of baseTin that holds it
  int charted = -1;  // for a vertex on a charted line: a charted node of that line, which tells its depth
};

struct GradedMesh
{
  std::vector<GradedVertex> onLines;          // numbered after the charted nodes
  std::vector<GradedVertex> free;             // numbered after those
  std::vector<ConstraintSegment> constraints; // of the chart, a segment with vertices on it in pieces
};

// Circumcentres of triangles that are too large for their place or too thin, until none is left that a vertex can
// mend. A segment of a charted isobath that keeps such a vertex away, and is longer than two of the cells that ask for
// it, gets a vertex in its middle instead (Ruppert 1995; Shewchuk 2002): the line stays where it is. Deterministic.
[[nodiscard]] GradedMesh gradedMesh(const GradedMeshInput &in);

} // namespace leadline
