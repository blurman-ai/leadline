#pragma once

#include <array>
#include <cstdint>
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
struct TinField;

// Distances in world metres; negative where there is nothing of the kind in the same water.
struct DepthEvidence
{
  EvidenceClass ground = EvidenceClass::Assumed; // from the lines alone, never Measured
  bool shoreStrip = false;                       // assumed, between a shore and an isobath
  double stepM = 0.0;                            // between the levels of bounded ground
  double widthM = 0.0;                           // water between the lines around the place; 0 outside all lines
  double soundingM = -1.0;                       // to the nearest charted sounding in sight
  double isobathM = -1.0; // to the nearest isobath of this water, exactly 0 on it; a shore is not a depth
};

// The lines of the chart are triangulated without the soundings. A triangle with corners on two levels has the depth
// between them; one whose corners share a level says nothing, whatever a surface puts there (Ware 1998). A flat
// triangle in a mere bend of one line belongs to the water in front of it: its angle there is over 135 degrees, so the
// line turns by less than 90, the limit at which two shores face each other in #119. Quays have no depth of their own,
// and a shore is no second level: the strip between it and the first isobath is assumed. Depth-area interiors give no
// depth. A restored border is part of the water geometry but is excluded from the charted-isobath distance, and the
// support points of the neatline take no part.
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
    std::vector<Segment> isobaths; // grid, in the order of the index
    SegmentIndex isobathIndex;
  };

  void setLevels(const SparseChart &chart, const CdtInput &lines);
  void splitWaters();
  void fillSoundings(const SparseChart &chart);
  void fillIsobaths();
  void judge();
  // Greatest difference of level between the corners of a face; the shore counts as 0 m only on request.
  [[nodiscard]] double levelStep(int face, bool withShore) const;
  [[nodiscard]] bool isBlunt(const std::array<Point, 3> &corner, std::size_t k) const;
  [[nodiscard]] int acrossBend(int face) const;
  [[nodiscard]] double widthAt(int face) const;
  [[nodiscard]] std::array<double, 2> world(std::array<double, 2> g) const;
  [[nodiscard]] std::array<double, 2> world(Point p) const;
  [[nodiscard]] double isobathDistance(const Water &water, std::array<double, 2> grid) const;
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
  std::vector<Segment> restoredIsobathSegments_;
};

// What the triangles of the chart itself (soundings, isobaths and coast, no computed vertex) say about the depth inside
// them (#257). By the triangle test of sounding selection no depth inside a triangle of charted depths is shoaler than
// its shoalest corner (Kastrisios et al. 2019, DOI 10.1080/10095020.2019.1618636, who apply it to soundings and
// isobaths together). Here a triangle limits the depth from both sides when every corner is a charted depth, one at
// least a sounding, and the corners agree within one contour interval of the place.
//
// Not so in a channel: where a sounding has two shores or two branches of one isobath on opposite sides, the triangles
// between it and them say nothing about the ground up and down the channel.
class ChartedTriangles
{
public:
  ChartedTriangles() = default;
  // `tin` is the triangulation of `chart`.
  ChartedTriangles(const SparseChart &chart, const TinField &tin, const Dcel &dcel, const Quantizer &q);

  [[nodiscard]] bool isSounding(int vertex) const { return kind_[static_cast<std::size_t>(vertex)] == Kind::Sounding; }
  [[nodiscard]] bool isBounded(int face) const { return bounded_[static_cast<std::size_t>(face)] != 0; }
  // Width of the gap between charted data around a face, metres: twice the distance from the middle of a side that is
  // no charted line to the nearest sounding or line, the widest side counts.
  [[nodiscard]] double gapM(int face) const { return gapM_[static_cast<std::size_t>(face)]; }

private:
  enum class Kind : char
  {
    Shore, // coast or quay: no depth
    Isobath,
    Sounding
  };

  void setKinds(const SparseChart &chart, const TinField &tin);
  [[nodiscard]] std::vector<char> soundingsInChannels(const TinField &tin, const Dcel &dcel, const Quantizer &q) const;
  void judge(const SparseChart &chart, const TinField &tin, const Dcel &dcel, const std::vector<char> &inChannel);
  // Lines, and soundings as pieces without length, world metres.
  [[nodiscard]] std::vector<std::pair<std::array<double, 2>, std::array<double, 2>>>
  chartedPieces(const Dcel &dcel, const Quantizer &q) const;
  void measureGaps(const Dcel &dcel, const Quantizer &q);

  std::vector<Kind> kind_;    // per vertex
  std::vector<char> bounded_; // per face
  std::vector<double> gapM_;  // per face
};

} // namespace leadline
