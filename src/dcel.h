#pragma once

#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "cdt.h"
#include "point.h"

namespace leadline
{

// Half-edge in DCEL: directed edge bounding one face (triangle). twin — opposite
// half-edge (or -1 on convex hull boundary); next — next along face traversal (CCW).
struct HalfEdge
{
  int origin = -1; // vertex origin
  int twin = -1;   // opposite half-edge, -1 on boundary
  int next = -1;   // next half-edge in face traversal
  int face = -1;   // triangle index
  bool constrained = false;
  bool wall = false; // break-edge: adjacency severed (neighborFace -> -1)
};

// Half-edge data structure over triangulation. Face k is triangle k; its three half-edges are
// 3k, 3k+1, 3k+2. Owns adjacency for downstream stages (gradient/flow/contouring over TIN).
struct Dcel
{
  std::vector<Point> vertices;
  std::vector<HalfEdge> halfEdges;
};

// Build DCEL from constrained triangulation (transfers constrained/wall flags to half-edges).
Dcel buildDcel(const ConstrainedTriangulation &ct);

// End vertex of half-edge he (= origin of its next).
[[nodiscard]] int halfEdgeDest(const Dcel &dcel, int he);

// Apex (third vertex, opposite he) of he's triangular face = origin of next(next(he)).
[[nodiscard]] int apexOf(const Dcel &dcel, int he);

// Face across half-edge he accounting for walls: -1 if he is a wall (barrier) or hull boundary.
[[nodiscard]] int neighborFace(const Dcel &dcel, int he);

// Vertex lookup by exact integer coordinate (chart originals are never moved, so a chart point maps
// to at most one node). Shared by layers that bind chart geometry back to mesh nodes (viewer
// slope-lines, hLocal fill).
[[nodiscard]] std::map<std::pair<std::int64_t, std::int64_t>, int> vertexIndex(const Dcel &dcel);

} // namespace leadline
