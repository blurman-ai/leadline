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

struct CdtInput;
struct P1Triangle;
struct TinField;

// One 1-ring neighbour of a live vertex with its relaxation weight (#200 local relaxation, mean-value
// weights since #203). Dimensionless relative to the ring: only the ratios matter to the sweep.
struct VertexNeighbour
{
  int v = -1;
  double weight = 0.0;
};

// --- Live constrained TIN (task 153) -----------------------------------------------------------
// What one local insertion did to the face set. Slots are stable: a slot whose triangle was rewritten
// died and a new face was born in it (version + 1).
struct TopologyChange
{
  std::vector<int> vanished; // slots rewritten by the insertion (split target + flipped pairs)
  std::vector<int> created;  // newborn live faces: rewritten slots + appended slots
  std::vector<int> ring;     // surviving faces adjacent to a vanished/created face (sorted, unique)
};

// Long-lived constrained TIN: built once from CdtInput, then updated ONE point at a time without a
// rebuild — the owner-face identity the insertion scheduler needs. Face slot k of a fresh mesh is
// triangle k of delaunayConstrained (the TinField / Dcel index); every rewrite bumps the slot's
// version, so a candidate can prove its owner is still the same topological object.
// One insertion = split the containing face + Lawson legalization (free interior edges only:
// constrained and wall edges never flip). Originals are immutable, inserted vertices append. Outside
// created ∪ ring every face keeps its triangle, its neighbours and its version. Deterministic.
class LiveCdt
{
public:
  explicit LiveCdt(const CdtInput &in);
  // Restore a live mesh from a prebuilt constrained triangulation of `in` (same vertex order/depths).
  // `originalNodeCount` preserves the pinned chart prefix when `in` already contains free vertices.
  LiveCdt(const CdtInput &in, const ConstrainedTriangulation &ct, int originalNodeCount);
  ~LiveCdt();
  LiveCdt(const LiveCdt &) = delete;
  LiveCdt &operator=(const LiveCdt &) = delete;
  LiveCdt(LiveCdt &&) noexcept;
  LiveCdt &operator=(LiveCdt &&) noexcept;

  [[nodiscard]] int faceCount() const;
  [[nodiscard]] int vertexCount() const;
  [[nodiscard]] std::uint64_t version(int face) const;
  [[nodiscard]] Triangle face(int face) const;
  // The same face as a raw P1 triangle (corners + depths), for the shared face helpers.
  [[nodiscard]] P1Triangle faceP1(int face) const;
  [[nodiscard]] const Point &vertex(int v) const;
  [[nodiscard]] double depth(int v) const;
  // Apex of the face across edge k (the edge opposite vertex k); -1 on the convex hull.
  [[nodiscard]] int apexAcross(int face, int k) const;
  // Edge k is free: neither constrained nor a wall (walls are constrained too).
  [[nodiscard]] bool edgeFree(int face, int k) const;
  // Edge k is a wall break-line constraint.
  [[nodiscard]] bool edgeWall(int face, int k) const;
  // Insert p strictly inside `face` (exact orient2d; anything else returns -1 and changes nothing).
  // Returns the new vertex index and reports what the insertion changed.
  int insert(const Point &p, double z, int face, TopologyChange &change);
  // Current mesh as a TinField: live faces in slot order, constraints as built.
  [[nodiscard]] TinField snapshot() const;
  // The input with wall depths resolved and inserted vertices appended as free nodes.
  [[nodiscard]] const CdtInput &input() const;
  // Appended (free) vertices are [originalVertexCount(), vertexCount()); the prefix is the chart.
  [[nodiscard]] int originalVertexCount() const;
  // Write the depth of an APPENDED vertex. Original chart vertices are pinned: the call returns false
  // and changes nothing. Used by the #200 local relaxation, never by a height-assignment shortcut.
  [[nodiscard]] bool setDepth(int v, double z);
  // Barrier-guarded 1-ring of v: wall break-lines and edges crossing the water/land sign are never
  // blended through (#130 class). Coordinate order, so a traversal is relabelling-invariant.
  [[nodiscard]] std::vector<int> ringVertices(int v) const;
  // Live face slots incident to v (sorted by slot id for deterministic local submesh assembly, #216).
  [[nodiscard]] std::vector<int> incidentFaces(int v) const;
  // True when edge (u, v) is neither a wall break-line nor a water<->land crossing (#130/#216).
  [[nodiscard]] bool edgeBlendsThrough(int u, int v) const;
  // Barrier-guarded 1-ring of v with its mean-value relaxation weights (Floater 2003), the angles taken
  // in the metric the two axis scales define (grid units per world unit; equal scales are isotropic).
  // Positive and linear-precise: sum_j w_j (p_j - p) = 0, so a sweep reproduces an affine surface exactly.
  // Rings a barrier cut open (a sector reaches pi) fall back to inverse-distance weights.
  // Deterministically ordered by neighbour coordinate, so a sweep over a stencil is relabelling-invariant.
  [[nodiscard]] std::vector<VertexNeighbour> vertexNeighbours(int v, double scaleX, double scaleY) const;

  // Defined in .cpp: slot table + edge incidence. Named by the local helpers there.
  struct Impl;

private:
  std::unique_ptr<Impl> impl_;
};

} // namespace leadline
