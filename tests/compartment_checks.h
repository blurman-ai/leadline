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

inline bool inBarrier(const std::vector<CompartmentBarrier> &barriers, const Segment &s)
{
  return std::any_of(barriers.begin(), barriers.end(),
                     [&](const CompartmentBarrier &b)
                     {
                       const std::vector<Segment> parts = lineSegments(b.line);
                       return std::any_of(parts.begin(), parts.end(), [&](const Segment &t)
                                          { return (s.a == t.a && s.b == t.b) || (s.a == t.b && s.b == t.a); });
                     });
}

// Every land or wall edge inside the ring is part of a reported hole or barrier.
template <typename Water> void checkNothingUnreported(const SparseChart &chart, const Water &c)
{
  const RingRegion region(c.boundary);
  std::vector<RingRegion> holes;
  for (const CompartmentHole &h : c.holes)
  {
    holes.emplace_back(h.ring);
  }
  const auto check = [&](const Segment &s)
  {
    CHECK(!region.entered(s.a, s.b) || inBarrier(c.barriers, s) ||
          std::any_of(holes.begin(), holes.end(), [&](const RingRegion &h) { return !h.left(s.a, s.b); }));
  };
  for (const LandArea &land : chart.land)
  {
    std::for_each(land.boundary.begin(), land.boundary.end(), check);
  }
  for (const Wall &wall : chart.walls)
  {
    const std::vector<Segment> parts = lineSegments(wall.line);
    std::for_each(parts.begin(), parts.end(), check);
  }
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
    checkNothingUnreported(chart, c);
    CHECK(c.parent < 0 ||
          RingRegion(set.compartments[static_cast<std::size_t>(c.parent)].boundary).contains(c.boundary));
  }
}

inline bool sameEnds(const CompartmentClosure &c, const JunctionEnd &e)
{
  return (c.a.pos == e.a && c.b.pos == e.b) || (c.a.pos == e.b && c.b.pos == e.a);
}

inline bool entersRing(const WaterCompartment &c, const std::vector<Point> &ring)
{
  const RingRegion region(ring);
  for (std::size_t i = 0; i < c.boundary.size(); ++i)
  {
    if (region.entered(c.boundary[i], c.boundary[(i + 1) % c.boundary.size()]))
    {
      return true;
    }
  }
  return false;
}

// A junction and the closures that end there point at each other and share both end points.
inline void checkJunctions(const SparseChart &chart, const WaterCompartmentSet &set)
{
  std::size_t linked = 0;
  for (const WaterJunction &j : set.junctions)
  {
    CHECK(&j == &set.junctions[static_cast<std::size_t>(j.id)]);
    CHECK(j.ends.size() >= 2);
    CHECK(j.boundary.empty() || ringIsSimple(j.boundary));
    CHECK(j.boundary.empty() || ringTwiceArea(j.boundary) > 0);
    for (const JunctionEnd &e : j.ends)
    {
      CHECK(j.boundary.empty() || (std::count(j.boundary.begin(), j.boundary.end(), e.a) == 1 &&
                                   std::count(j.boundary.begin(), j.boundary.end(), e.b) == 1));
      if (e.closure >= 0)
      {
        const CompartmentClosure &c = set.compartments.at(static_cast<std::size_t>(e.compartment))
                                          .closures.at(static_cast<std::size_t>(e.closure));
        CHECK(c.junction == j.id && sameEnds(c, e));
        CHECK(j.boundary.empty() || !entersRing(set.compartments[static_cast<std::size_t>(e.compartment)], j.boundary));
        ++linked;
      }
    }
    if (!j.boundary.empty())
    {
      checkNothingUnreported(chart, j);
    }
  }
  for (const WaterCompartment &c : set.compartments)
  {
    for (const CompartmentClosure &cl : c.closures)
    {
      CHECK(cl.role != ClosureRole::Junction || cl.junction >= 0);
      linked -= cl.junction >= 0 ? 1 : 0;
    }
  }
  CHECK(linked == 0);
}

inline WaterCompartmentSet detectChecked(const SparseChart &chart)
{
  const WaterCompartmentSet set = detectWaterCompartments(chart);
  checkInvariants(chart, set);
  checkJunctions(chart, set);
  return set;
}

} // namespace leadline
