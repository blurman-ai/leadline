#pragma once

#include <algorithm>
#include <cstddef>
#include <utility>
#include <vector>

#include "chart_reader.h"
#include "geomorph/embayment.h"
#include "geomorph/ring_topology.h"
#include "test_harness.h"

// Geometry checks shared by the water-compartment tests (#119).
namespace leadline
{

inline std::vector<Segment> lineSegments(const std::vector<Point> &line)
{
  std::vector<Segment> out;
  for (std::size_t i = 0; i + 1 < line.size(); ++i)
  {
    out.push_back({line[i], line[i + 1]});
  }
  return out;
}

inline Segment sourceEdge(const SparseChart &chart, const CompartmentBoundarySegment &part, int edge)
{
  const std::size_t e = static_cast<std::size_t>(edge);
  const std::size_t o = static_cast<std::size_t>(part.objectIndex);
  Segment s;
  if (part.source == CompartmentBoundarySource::Contour)
  {
    s = chart.contours.at(o).segments.at(e);
  }
  else if (part.source == CompartmentBoundarySource::LandArea)
  {
    s = chart.land.at(o).boundary.at(e);
  }
  else
  {
    s = {chart.walls.at(o).line.at(e), chart.walls.at(o).line.at(e + 1)};
  }
  if (part.reversed)
  {
    std::swap(s.a, s.b);
  }
  return s;
}

// Rebuild the ring only from the provenance records and the original chart objects.
inline std::vector<Segment> ringFromProvenance(const SparseChart &chart, const WaterCompartment &c)
{
  std::vector<Segment> out;
  std::size_t closure = 0;
  for (const CompartmentBoundarySegment &part : c.boundarySegments)
  {
    if (part.objectIndex < 0)
    {
      ++closure;
      continue;
    }
    for (int k = 0; k <= part.edgeEnd - part.edgeBegin; ++k)
    {
      out.push_back(sourceEdge(chart, part, part.reversed ? part.edgeEnd - k : part.edgeBegin + k));
    }
  }
  CHECK(closure == c.closures.size());
  return out;
}

inline bool inBarrier(const WaterCompartment &c, const Segment &s)
{
  return std::any_of(c.barriers.begin(), c.barriers.end(),
                     [&](const CompartmentBarrier &b)
                     {
                       const std::vector<Segment> parts = lineSegments(b.line);
                       return std::any_of(parts.begin(), parts.end(), [&](const Segment &t)
                                          { return (s.a == t.a && s.b == t.b) || (s.a == t.b && s.b == t.a); });
                     });
}

// Geometry every compartment must satisfy, whatever the detector decided.
inline void checkInvariants(const SparseChart &chart, const WaterCompartmentSet &set)
{
  for (const WaterCompartment &c : set.compartments)
  {
    CHECK(ringIsSimple(c.boundary));
    CHECK(ringTwiceArea(c.boundary) > 0);
    // Every non-closure ring edge is an original chart edge, in ring order.
    const std::vector<Segment> charted = ringFromProvenance(chart, c);
    CHECK(charted.size() + c.closures.size() == c.boundary.size());
    std::size_t matched = 0;
    for (std::size_t i = 0; i < c.boundary.size() && matched < charted.size(); ++i)
    {
      matched += charted[matched].a == c.boundary[i] && charted[matched].b == c.boundary[(i + 1) % c.boundary.size()];
    }
    CHECK(matched == charted.size());
    const RingRegion region(c.boundary);
    for (const CompartmentHole &h : c.holes)
    {
      CHECK(region.contains(h.ring));
    }
    for (const LandArea &land : chart.land)
    {
      for (const Segment &s : land.boundary)
      {
        const bool inHole = std::any_of(c.holes.begin(), c.holes.end(),
                                        [&](const CompartmentHole &h) { return !RingRegion(h.ring).left(s.a, s.b); });
        CHECK(inHole || !region.entered(s.a, s.b) || inBarrier(c, s));
      }
    }
    // No wall inside goes unreported either.
    for (const Wall &wall : chart.walls)
    {
      for (const Segment &s : lineSegments(wall.line))
      {
        const bool inHole = std::any_of(c.holes.begin(), c.holes.end(),
                                        [&](const CompartmentHole &h) { return !RingRegion(h.ring).left(s.a, s.b); });
        CHECK(inHole || !region.entered(s.a, s.b) || inBarrier(c, s));
      }
    }
    CHECK(c.parent < 0 ||
          RingRegion(set.compartments[static_cast<std::size_t>(c.parent)].boundary).contains(c.boundary));
  }
}

inline WaterCompartmentSet detectChecked(const SparseChart &chart)
{
  const WaterCompartmentSet set = detectWaterCompartments(chart);
  checkInvariants(chart, set);
  return set;
}

} // namespace leadline
