#pragma once

#include <memory>
#include <vector>

#include "point.h"

namespace leadline
{

// Triangle as a triplet of indices into the vertex array (oriented counter-clockwise, CCW).
struct Triangle
{
  int a = 0;
  int b = 0;
  int c = 0;
};

// CCW-oriented triangle from three vertex indices (exact orient2d > 0 => already CCW, else swap b,c).
[[nodiscard]] Triangle ccwTriangle(const std::vector<Point> &v, int a, int b, int c);

struct Triangulation
{
  std::vector<Point> vertices;
  std::vector<Triangle> triangles;
};

// Delaunay triangulation of a point set (Bowyer–Watson) using exact predicates (orient2d/inCircle).
// Super-triangle is added and removed; result contains only the original vertices.
// Points must lie within kGridMax (see grid.h). Currently WITHOUT constraints (CDT and walls are
// the next step of Stage 2).
Triangulation delaunay(const std::vector<Point> &points);

// Constraint: an edge between two EXISTING vertices (indices in points) that must
// be present in the TIN. wall=true marks a break-edge (wall/quay) — the DCEL breaks
// adjacency along it (Stage 2). Endpoints are existing vertices; insertion introduces no new points.
struct ConstraintSegment
{
  int u = 0;
  int v = 0;
  bool wall = false;
};

// Triangulation + edges marked as constrained (after insertion and possible splitting at
// collinear vertices). constrained lists the actual TIN edges, not the original segments.
struct ConstrainedTriangulation
{
  Triangulation mesh;
  std::vector<ConstraintSegment> constrained;
};

// Constrained Delaunay (Anglada, see DECISIONS): vertices are immutable; each constraint segment
// is present as a union of edges; outside constraints — Delaunay. Intersecting constraints
// (would require a constructed point) are NOT supported — detection → exception (v1: single chart).
ConstrainedTriangulation delaunayConstrained(const std::vector<Point> &points,
                                             const std::vector<ConstraintSegment> &constraints);

// --- Incremental local insertion (task 078) ---------------------------------------------------
// Long-lived handle over a Delaunay mesh: super-triangle and adjacency from 076 PERSIST between
// insertions, so inserting a single point = walk-locate + BFS-cavity + fan locally, without rebuild.
// Semantics: the triangle set after a series of insertVertex(...) calls matches delaunay() for the
// same points (Delaunay is unique outside co-circular degeneracies; insertion order is the same).
// Implementation in .cpp (PImpl to avoid dragging Builder/predicates into the header).
class IncrementalDelaunay
{
public:
  // Build an initial mesh from seed points (like delaunay): super-triangle is added and retained.
  explicit IncrementalDelaunay(const std::vector<Point> &seed);
  ~IncrementalDelaunay();

  IncrementalDelaunay(const IncrementalDelaunay &) = delete;
  IncrementalDelaunay &operator=(const IncrementalDelaunay &) = delete;

  // Insert ONE point locally into the existing mesh; return the index of the new vertex.
  // The point must be integral and strictly inside the current convex hull of seed points.
  int insertVertex(const Point &p);

  // Snapshot: only original vertices (super-triangle removed), CCW triangles without super-vertices.
  [[nodiscard]] Triangulation snapshot() const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace leadline
