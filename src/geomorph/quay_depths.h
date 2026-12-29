#pragma once

#include <map>
#include <optional>
#include <utility>
#include <vector>

#include "chart.h"
#include "tin_field.h"

namespace leadline
{

// Chart evidence on a directed wall side. Its water face lies on the left.
class QuayDepths
{
public:
  QuayDepths(const SparseChart &chart, const TinField &base);
  [[nodiscard]] bool empty() const { return walls_.empty(); }
  [[nodiscard]] std::optional<double> top(Point a, Point b) const;
  [[nodiscard]] std::optional<double> charted(Point p) const;
  [[nodiscard]] std::optional<double> dredged(Point a, Point b) const;
  [[nodiscard]] std::optional<double> foot(Point a, Point b, Point end) const;

private:
  using Key = std::pair<std::int64_t, std::int64_t>;
  struct Area
  {
    const DeparePolygon *source;
    Point min;
    Point max;
  };
  void indexAreas(const SparseChart &chart);
  void indexObservations(const SparseChart &chart, const TinField &base);
  [[nodiscard]] std::optional<double> areaDepth(Point a, Point b, bool dredged) const;
  [[nodiscard]] std::optional<double> soundingDepth(Point a, Point b, Point end) const;

  std::vector<std::pair<Segment, double>> walls_;
  std::vector<Area> areas_;
  std::map<Key, double> charted_;
  std::map<Key, std::vector<Sounding>> adjacent_;
};

} // namespace leadline
