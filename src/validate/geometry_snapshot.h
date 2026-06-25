#pragma once

#include <cstdio>
#include <vector>

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// A read-only mesh snapshot: grid coordinates + depths at a single moment in time.
// Captures the TinField state (vertices + depth array). Two snapshots can be diffed
// to detect violations of CONSTRAINT #2: original vertices must never move.
// Fields are public (data carrier); no trailing underscore.
struct MeshSnapshot
{
  std::vector<Point> vertices; // grid coords (x, y) — parallel to depths
  std::vector<double> depths;  // z per vertex (parallel to vertices)
};

// Capture a snapshot of the TinField at the current moment.
// Copies tin.ct.mesh.vertices (grid coords) and tin.depth (z values).
// Assumes vertices and depths are parallel-indexed and depth.size() == vertices.size().
[[nodiscard]] MeshSnapshot captureSnapshot(const TinField &tin);

// Expected change region in grid coordinates (axis-aligned bounding box).
// Used to validate that moved/created vertices fall within a specified region.
// Fields are public (data carrier); no trailing underscore.
struct LocalityBox
{
  double minX = 0.0;
  double minY = 0.0;
  double maxX = 0.0;
  double maxY = 0.0;
};

// Diff output: vertex-based only (face/label diff deferred to later stage).
// Deterministic: indices in ascending order. Assumes append-only indexing
// (original vertices keep their indices; new vertices appended at the end).
// Fields are public (data carrier); no trailing underscore.
struct MeshDiff
{
  // CONSTRAINT #2 violation: indices of original vertices whose (x, y) coords changed.
  // Empty = no constraint violation.
  std::vector<int> movedSourceVertices;

  // Indices of newly created vertices: [before.vertices.size(), after.vertices.size()).
  // Empty = no new vertices were created.
  std::vector<int> createdVertices;

  // Maximum absolute depth change over shared (original) vertices:
  // max |after.depth[i] - before.depth[i]| for i in [0, before.size()).
  // 0.0 = all original depths unchanged.
  double maxZDelta = 0.0;

  // True if any moved or created vertex lies outside the expected LocalityBox.
  // Only set if a non-null LocalityBox pointer was passed to diffSnapshots.
  // False by default (no locality constraint).
  bool outsideLocality = false;
};

// Diff two snapshots in deterministic order. Detects vertex moves, created vertices,
// depth changes, and locality violations. The normal case is append-only indexing:
// after.vertices.size() >= before.vertices.size(), original vertex indices are stable,
// new vertices are appended at the end.
//
// Parameters:
//   before: snapshot before the operation
//   after: snapshot after the operation
//   expected: optional LocalityBox constraint. If non-null, sets outsideLocality=true
//            if any moved or created vertex falls outside [minX,maxX] × [minY,maxY].
//            If nullptr (default), outsideLocality stays false (no constraint).
//
// Returns: MeshDiff with populated movedSourceVertices, createdVertices, maxZDelta,
//          outsideLocality (as applicable).
[[nodiscard]] MeshDiff diffSnapshots(const MeshSnapshot &before, const MeshSnapshot &after,
                                     const LocalityBox *expected = nullptr);

// Write a human-readable summary of the diff to a file.
// Format: short lines showing violation counts and max values.
void writeMeshDiff(std::FILE *out, const MeshDiff &diff);

} // namespace leadline
