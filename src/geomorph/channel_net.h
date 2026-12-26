#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include "geomorph/charted_faces.h"
#include "geomorph/ring_topology.h"
#include "geomorph/segment_index.h"
#include "geomorph/thalweg_line.h"

namespace leadline
{

class ChartedLines;
struct ChannelMiddle;
struct ChannelWay;
struct IsobathPair;

// The middles of the channels as one network (#118): of channels inside each other the deepest keeps its line, the
// shallower ones go on from its ends. At a fork the line goes on into the deeper arm (#281), where the bed (#258) keeps
// to the middle.
class ChannelNet
{
public:
  // A vertex of a line of the network.
  struct Junction
  {
    int line = -1;
    std::size_t vertex = 0;
  };

  ChannelNet(const ChartedLines &charted, ChartedFaces faces, const std::vector<IsobathPair> &pairs);

  [[nodiscard]] const std::vector<ThalwegLine> &lines() const { return lines_; }
  [[nodiscard]] Point at(const Junction &j) const { return lines_[static_cast<std::size_t>(j.line)].line[j.vertex]; }

  // Nearest vertex of a channel line, for a place in the water of that channel from where the straight way to the line
  // only goes down. `level` is that of the banks at the place, `least` what the chart may not be shallower than.
  [[nodiscard]] std::optional<Junction> from(Point p, double level, double told, double reached) const;

  // The way from p to a place on a line meets that line nowhere else and crosses no other one.
  [[nodiscard]] bool isFirstMet(Point p, const Junction &to) const;

  // The way from a to b goes over a line from one side to the other.
  [[nodiscard]] bool crosses(Point a, Point b) const;

private:
  struct Box
  {
    Point low;
    Point high;

    [[nodiscard]] bool holds(Point p) const;
  };

  struct Water
  {
    RingRegion region;
    double level;
    Box box;

    [[nodiscard]] bool holds(Point p) const;
  };

  // What is known of a line besides its shape.
  struct State
  {
    double level;
    bool frontOpen; // water goes on past an end that no line has met
    bool backOpen;
    int network; // the same for lines that are joined, directly or by others
  };

  struct Stretch
  {
    std::vector<Point> at;
    std::vector<double> width;
    bool frontCut = false; // by the line of a deeper channel
    bool backCut = false;
    bool around = false; // goes around a bank

    void add(Point p, double wide);
    void dropBack();
    void turn();
  };

  // Where the ends of a stretch meet other lines.
  struct Joints
  {
    std::optional<Junction> front;
    std::optional<Junction> back;
  };

  void add(const IsobathPair &pair);
  [[nodiscard]] std::vector<Stretch> wetParts(const IsobathPair &pair, const ChannelMiddle &middle);
  bool goAround(Stretch &line, Point to, const std::set<int> &water, double level);
  void smooth(Stretch &line) const;
  static void eraseLoops(Stretch &line);
  void cutLoops(Stretch &line, double level) const;
  void tidy(Stretch &line, double level) const;
  void trimBack(Stretch &part, std::optional<Junction> &joint, double level) const;
  void trim(Stretch &part, Joints &joints, double level) const;
  static Stretch spaced(const Stretch &line);
  [[nodiscard]] std::vector<Stretch> freeParts(const Stretch &middle, double level) const;
  [[nodiscard]] bool isTaken(Point p, double width, double level, const std::vector<Junction> &laid) const;
  void addPart(const ChannelWay &way, double level, Stretch part);
  [[nodiscard]] bool isArm(const Stretch &part, const Joints &joints, double length, double level) const;
  void lay(ThalwegLine line, State state, const Joints &joints);

  void closeGaps();
  void joinEnd(std::size_t line, bool last);
  [[nodiscard]] std::optional<Junction> ahead(std::size_t line, bool last) const;
  [[nodiscard]] bool leadsDown(std::size_t line, Point end, const Junction &to) const;
  [[nodiscard]] bool runsBeside(Point end, Point to, double width) const;
  [[nodiscard]] bool isOn(Point p, const Junction &line) const;
  void unite(int a, int b);
  void closeEnd(const Junction &at);

  static Box boxOf(const std::vector<Point> &points, double margin);
  [[nodiscard]] std::vector<Junction> within(Point p) const;
  [[nodiscard]] double widthAt(const Junction &j) const;
  [[nodiscard]] std::vector<Junction> allVertices() const;
  [[nodiscard]] std::optional<Junction> nearest(const std::vector<Junction> &among, double level, Point p,
                                                double more) const;

  const ChartedLines &charted_;
  ChartedFaces faces_;
  std::vector<Water> waters_;
  std::vector<ThalwegLine> lines_;
  std::vector<State> states_;                  // per line
  std::vector<std::pair<Point, Point>> steps_; // of all lines
  SegmentIndex index_;
  std::vector<Box> boxes_; // per line, as wide as its channel; when all are laid
};

} // namespace leadline
