#pragma once

#include <array>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "geomorph/segment_index.h"
#include "interpolate/sample.h"

namespace leadline
{

struct SparseChart;

// The triangles of a chart as charted, asked about places in a channel (#258). A shot is a triangle edge that joins two
// vertices of charted lines without being a line itself: it dams the channel or bridges its walls.
class ChartedFaces
{
public:
  // The lines of `chart` have their own depth. `water` says per triangle whether it carries water; parts and ways keep
  // to it. Empty: the lines alone divide.
  ChartedFaces(const TinField &base, const SparseChart &chart, std::vector<char> water = {});

  [[nodiscard]] double depthAt(Point p); // NaN outside

  // The worst that a->b crosses or touches among the shots no call of cut() has crossed yet: `Walls` joins two lines at
  // `level` or shallower, `Inside` two deeper ones. An edge from one side of the level to the other is the slope
  // between them and does not count.
  enum class Shot
  {
    None,
    Inside,
    Walls
  };
  [[nodiscard]] Shot shotAcross(Point a, Point b, double level) const;
  void cut(Point a, Point b);

  // Depth of the chart at a sounding if it had not been taken: its triangles are replaced by the constrained Delaunay
  // triangulation of the hole they leave. Nothing for a sounding on a line or on the hull.
  [[nodiscard]] std::optional<double> without(Point sounding);

  // How deep a bed under walls at `level` may be at `p` for the lines that hold the triangle there: any depth where
  // none is deeper than the walls, that of the deeper line between it and a wall, NaN inside the deeper line, and
  // minus infinity on the slope from a deeper line to a shallower sounding or line: the chart leaves no room there.
  [[nodiscard]] double limitAt(Point p, double level);

  // The shallowest charted line at `level` or deeper that a-b crosses or touches, or infinity.
  [[nodiscard]] double lineAcross(Point a, Point b, double level) const;
  // The triangle at `p` has a corner on a line shallower than `depth`, so `p` is not inside a line of that depth.
  [[nodiscard]] bool besideShallower(Point p, double depth);

  // The shallowest charted line from `from` up to, but not, `to` that parts a sounding from every one of `places`, or
  // infinity: no way over the triangles joins them but across that line, a shallower one, or a triangle on which the
  // chart itself passes the depth of the line. A line that ends in the water between two of its own places has a way
  // round its end. Only triangles that `within` takes are a way: a gap in the line somewhere else on the chart does not
  // count.
  using Within = std::function<bool(const std::array<Point, 3> &)>;
  [[nodiscard]] double lineBetween(Point sounding, const std::vector<Point> &places, double from, double to,
                                   const Within &within);

  // The faces fall into parts that no line at `level` or shallower divides. Those along the inner side of a
  // counter-clockwise ring are its water; an island or a bank inside the ring is not.
  [[nodiscard]] std::set<int> waterOf(const std::vector<Point> &ring, double level);
  [[nodiscard]] bool inParts(Point p, const std::set<int> &parts, double level);

  // Shortest way from a to b through the middles of triangle sides, without the ends, in these parts of the water.
  // Empty if there is none.
  [[nodiscard]] std::vector<Point> wayAround(Point a, Point b, const std::set<int> &parts, double level);

private:
  struct Walk;

  void collectLines(const SparseChart &chart);
  void collectLevels();
  void collectShots();
  [[nodiscard]] int faceAt(Point p);
  [[nodiscard]] std::vector<int> facesAt(Point p);
  [[nodiscard]] int vertexAt(Point p);
  [[nodiscard]] std::pair<int, int> opposite(int face, int vertex) const;
  [[nodiscard]] std::optional<double> depthOver(const std::map<int, int> &ids,
                                                const std::vector<ConstraintSegment> &rim, Point p) const;
  [[nodiscard]] const std::vector<int> &partsAt(double level);
  [[nodiscard]] const std::vector<int> &watersAt(double level);
  void spreadParts(std::vector<int> &part, double level) const;
  void spreadPart(std::vector<int> &part, int from, double level) const;
  [[nodiscard]] Point middleOf(int side) const;
  void enter(Walk &walk, int face, int from);
  [[nodiscard]] std::vector<Point> wayTo(const Walk &walk, int side) const;
  [[nodiscard]] std::vector<int> nextTo(int face, double level) const;
  [[nodiscard]] std::array<Point, 3> cornersOf(int face) const;
  [[nodiscard]] bool joined(Point sounding, const std::vector<Point> &places, double level, const Within &within);
  [[nodiscard]] std::set<int> reachedFrom(std::vector<int> open, double level,
                                          const std::function<bool(int)> &takes) const;

  const TinField &base_;
  Dcel dcel_;
  std::vector<char> water_;              // per triangle, or empty
  std::vector<std::vector<int>> around_; // per vertex: its triangles
  std::vector<int> edgeOf_;              // per triangle: one of its half-edges
  std::vector<char> drawn_;              // per vertex: on a charted line
  std::vector<std::pair<Point, Point>> shots_;
  std::vector<std::pair<double, double>> shotDepth_; // at the two ends
  std::vector<char> cut_;                            // per shot
  SegmentIndex shotIndex_;
  std::vector<std::pair<Point, Point>> lines_; // of the chart
  std::vector<double> lineDepth_; // of the line itself: a vertex shared with a shallower line has the depth of that one
  SegmentIndex lineIndex_;
  std::vector<double> edgeLevel_;             // per half-edge: depth of the line on it, infinity without one
  std::vector<double> lineLevels_;            // all the depths of lines, rising
  std::map<double, std::vector<int>> parts_;  // per level: the part of every face
  std::map<double, std::vector<int>> waters_; // the same without the faces that pass the level
  int last_ = 0;
};

} // namespace leadline
