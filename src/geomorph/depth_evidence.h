#pragma once

#include <array>
#include <utility>
#include <vector>

#include "dcel.h"
#include "evidence_class.h"
#include "geomorph/hard_lines.h"
#include "geomorph/segment_index.h"
#include "point.h"
#include "quantizer.h"

namespace leadline
{

struct CdtInput;
struct SparseChart;

// Distances in world metres; negative where there is nothing of the kind in the same water.
struct DepthEvidence
{
  EvidenceClass ground = EvidenceClass::Assumed; // from the lines alone, never Measured
  bool shoreStrip = false;                       // assumed, between a shore and an isobath
  double stepM = 0.0;                            // between the levels of bounded ground
  double widthM = 0.0;                           // water between the lines around the place; 0 outside all lines
  double soundingM = -1.0;                       // to the nearest charted sounding in sight
  double isobathM = -1.0;                        // to the nearest isobath of this water; a shore is not a depth
};

// The lines of the chart are triangulated without the soundings. A triangle with corners on two levels has the depth
// between them; one whose corners share a level says nothing, whatever a surface puts there (Ware 1998). A flat
// triangle in a mere bend of one line belongs to the water in front of it: its angle there is over 135 degrees, so the
// line turns by less than 90, the limit at which two shores face each other in #119. Quays have no depth of their own,
// and a shore is no second level: the strip between it and the first isobath is assumed. The borders of depth areas
// are no isobaths and take no part, neither do the support points of the neatline.
class DepthEvidenceMap
{
public:
  explicit DepthEvidenceMap(const SparseChart &chart);

  // At the double-grid point `q`, which may lie on a line; `inWater` tells the side of the line that is meant.
  // `hint` is any face number of the last answer, for speed only.
  [[nodiscard]] DepthEvidence at(std::array<double, 2> q, std::array<double, 2> inWater, int &hint) const;

private:
  // Water between the lines: what soundings and isobaths it holds, world metres.
  struct Water
  {
    std::vector<std::array<double, 2>> soundings;
    SegmentIndex soundingIndex;
    SegmentIndex isobathIndex;
  };

  void setLevels(const SparseChart &chart, const CdtInput &lines);
  void splitWaters();
  void fillSoundings(const SparseChart &chart);
  void fillIsobaths();
  void judge();
  // Greatest difference of level between the corners of a face; the shore counts as 0 m only on request.
  [[nodiscard]] double levelStep(int face, bool withShore) const;
  [[nodiscard]] int acrossBend(int face) const;
  [[nodiscard]] double widthAt(int face) const;
  [[nodiscard]] std::array<double, 2> world(std::array<double, 2> g) const;
  [[nodiscard]] std::array<double, 2> world(Point p) const;
  [[nodiscard]] double soundingDistance(const Water &water, std::array<double, 2> grid, Point eye, double reachM) const;

  Quantizer quant_;
  ConstrainedTriangulation ct_;
  Dcel dcel_;
  std::vector<double> level_; // per vertex; 0 on a shore, NaN on a quay
  std::vector<char> onIsobath_;
  std::vector<int> waterOf_; // per face
  std::vector<Water> waters_;
  std::vector<DepthEvidence> ground_; // per face, without the distances
  HardLines lines_;                   // all charted lines, grid
  SegmentIndex linesWorld_;
};

} // namespace leadline
