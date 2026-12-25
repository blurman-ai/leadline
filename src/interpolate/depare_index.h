#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "chart.h"
#include "point.h"
#include "quantizer.h"

namespace leadline
{

// Point-containment index over the chart's DEPARE depth areas (enc_breakthrough). A DEPARE area is
// an HONEST charted bracket [DRVAL1, DRVAL2] for every position inside it: JP deep fairways are
// bracketed [20,200] while the contour ladder tops out at 30 m, NO fjord basins to 650 m, dredged
// channels are exact zmin==zmax project depths. The interpolator currently ignores all of that;
// this index lets depth-bearing ops clamp their output into the containing area's range (only ever
// TIGHTENS a clamp with charted data — no fabrication).
//
// Containment: even-odd parity over the area's boundary segments (exterior rings + holes), crossings
// counted at the query row against segments bucketed into global y-bands (fixed in-band iteration
// order — the answer never depends on hash or map iteration). Most-specific area wins: smallest
// bracket span, ties by lower zmin then chart order. Deterministic.

struct DepareRange
{
  double zmin = 0.0;
  double zmax = 0.0;
};

class DepareIndex
{
public:
  DepareIndex(const std::vector<DeparePolygon> &depare, const Quantizer &quant, double cellM);

  [[nodiscard]] bool empty() const { return areas_.empty(); }

  // Opens each bound that a sounding inside the area breaks (#262). DRVAL1 and DRVAL2 are to be the shallowest and
  // deepest depth of the area (S-57 UOC 5.4.3), so an area with a deeper sounding was given the value of a contour, and
  // how deep it is between the soundings it does not say. The other bound stays.
  void openBrokenBounds(const std::vector<Sounding> &soundings);

  // Most-specific containing area bracket; nullopt when the point is outside every area.
  [[nodiscard]] std::optional<DepareRange> containing(const Point &p) const;

private:
  struct SegY
  {
    double ax = 0.0;
    double ay = 0.0;
    double bx = 0.0;
    double by = 0.0;
    std::size_t area = 0;
  };

  // Crossing parity of one boundary segment at query row py, right of px (even-odd test).
  static bool crossesRight(const SegY &s, double py, double px);

  // Most-specific containing area among the odd-parity ones: smallest span, ties by lower zmin.
  [[nodiscard]] std::optional<std::size_t> mostSpecific(const std::vector<int> &crossings) const;
  [[nodiscard]] std::optional<std::size_t> areaAt(const Point &p) const;

  [[nodiscard]] SegY makeSegY(const Segment &s, std::size_t area) const;
  void addArea(const DeparePolygon &d, std::size_t area, double &yMin, double &yMax);
  void buildBands();

  Quantizer quant_;
  double cell_ = 100.0;
  double yMin_ = 0.0;
  std::vector<DepareRange> areas_;
  std::vector<DepareRange> bounds_; // what containing() answers; areas_ keeps the charted span for the choice
  std::vector<SegY> pending_;       // world-frame segments between addArea and buildBands
  double yMinPending_ = 0.0;
  double yMaxPending_ = 0.0;
  std::vector<std::vector<SegY>> bands_; // global y-bands of world-metre rows
};

} // namespace leadline
