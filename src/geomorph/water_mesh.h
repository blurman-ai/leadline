#pragma once

#include <cmath>
#include <vector>

#include "dcel.h"
#include "point.h"

namespace leadline
{

// Metres per grid unit along each axis; turns grid differences into shape measures, never into a predicate.
struct GridMetric
{
  double x = 1.0;
  double y = 1.0;

  [[nodiscard]] double distance(Point a, Point b) const
  {
    return std::hypot(static_cast<double>(b.x - a.x) * x, static_cast<double>(b.y - a.y) * y);
  }
};

// One charted shore edge. The caller keeps the list; the mesh refers to its edges by index.
struct ShoreEdge
{
  Point a;
  Point b;
  bool coast = true;      // a coastline or quay; false for a land edge alone, which may be the limit of the chart
  int landArea = -1;      // LandArea whose boundary holds this edge, -1 for a wall that bounds no charted land
  bool bothSides = false; // water on both sides unless land says otherwise: an isobath, not a shore (#255)
};

// Triangulation of the shore vertices alone (#119). Its only constraints are the shore edges, so a
// triangle is entirely water or entirely land, and a free edge is a clear line of sight between two shore
// vertices (Prasad 1997; Lewandowicz & Flisek 2020). A scaffold for shape, never a depth surface.
struct WaterMesh
{
  static constexpr int kFree = -1;
  static constexpr int kSplitShore = -2; // part of a shore edge that another shore vertex divides

  // Position of a triangle corner along the shore. Walks keep the water on their left; a walk ends where
  // the triangulation ends, so two corners of different walks have no shore between them.
  struct Station
  {
    int walk = -1;
    int next = -1; // following station of the walk, -1 at its open end
    int side = -1; // half-edge that leads to `next`
    double arcM = 0.0;
  };

  Dcel dcel;
  std::vector<char> water;         // per triangle
  std::vector<int> shore;          // per half-edge: index of the shore edge, or one of the constants above
  std::vector<int> stationOf;      // per half-edge of a water triangle: station of its origin corner
  std::vector<Station> stations;   //
  std::vector<double> walkLengthM; // closed walks only; 0 for an open walk

  [[nodiscard]] const HalfEdge &at(int he) const { return dcel.halfEdges[static_cast<std::size_t>(he)]; }
  [[nodiscard]] Point origin(int he) const { return dcel.vertices[static_cast<std::size_t>(at(he).origin)]; }
  [[nodiscard]] bool isShore(int he) const { return shore[static_cast<std::size_t>(he)] != kFree; }

  // Length of shore from the origin of `he` to its end with the water on the left: the shore that lies
  // behind the edge as seen from its triangle. Infinite when no shore joins the two.
  [[nodiscard]] double shoreBehindM(int he) const;
};

[[nodiscard]] WaterMesh buildWaterMesh(const std::vector<ShoreEdge> &shore, const GridMetric &metric);

} // namespace leadline
