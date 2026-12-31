#pragma once

#include <vector>

#include "cdt.h"
#include "point.h"

namespace leadline
{

struct CdtInput;
struct TinField;
struct Triangulation;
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

// #302: the seabed bends where a held isobath ends in the water: the chart ends it there, or its last side has two
// depths
// (#300). The computed isobaths turn in the gap between the end and the nearest charted line of another depth, so that
// gap sets the cell. `mesh` is the triangulation of `held`; lines that end on its rim are cut by the chart and count
// for nothing, nor does the end of a wall. `formCellM` is the cell of a bank or a pit at every charted node, or empty:
// no places then. The cell at an end is at least a third of it, and an end whose gap has no room for that asks for
// nothing.
[[nodiscard]] std::vector<FinePlace> placesOfLineEnds(const CdtInput &held, const Triangulation &mesh,
                                                      const Quantizer &q, const std::vector<double> &formCellM);

// #314: a sounding nearer to a charted line of another depth than a third of a cell. The step between the two then
// lies in needles as long as the cells beside them, and shows as a wall with a notch. The gap sets the cell there, at
// least a third of `formCellM`. A sounding with room round it asks for nothing (M4). `cellM` is the cell of open water
// at every charted node.
[[nodiscard]] std::vector<FinePlace> placesOfTightGaps(const CdtInput &held, const Quantizer &q,
                                                       const std::vector<double> &formCellM,
                                                       const std::vector<double> &cellM);

} // namespace leadline
