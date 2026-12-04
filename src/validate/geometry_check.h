#pragma once

#include <cstdio>
#include <string>
#include <vector>

#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

enum class ViolationKind
{
  NonFiniteDepth,
  // DegenerateTriangle = EXACT collinearity (orient2d == 0) only. Thin slivers (area > 0) are NOT
  // flagged here: sliver detection is threshold-based/calibrated and lives in geomorph/sliver.
  // See JOURNEY 2026-06-25 (validation campaign, finding A).
  DegenerateTriangle,
  NonManifoldEdge,
  MissingVertexRef
};

[[nodiscard]] const char *violationKindName(ViolationKind k);

struct Violation
{
  ViolationKind kind;
  int face;           // offending face (or a face incident to the offending entity)
  double x, y;        // grid coords of the offending entity (e.g. face centroid / vertex)
  std::string detail; // short human string
};

// Deterministic, read-only geometry smoke check. Scans the current mesh and returns
// a flat list of concrete violations (face id + coordinates + detail). No before/after,
// no domain/label rules here. Iterates in ascending index order for determinism.
[[nodiscard]] std::vector<Violation> geometrySmokeCheck(const TinField &tin, const Dcel &dcel);

// Write violations to a file in flat list format (one per line).
void writeViolations(std::FILE *out, const std::vector<Violation> &violations);

// Local-Delaunay / constraint audit of a triangulation (#153): what a CDT must satisfy once built and
// after every local insertion. All counts must be zero.
struct CdtLegality
{
  int inverted = 0;           // faces that are not strictly CCW (exact orient2d <= 0)
  int badIncidence = 0;       // edges with more than two incident faces, or two faces on one side
  int nonDelaunay = 0;        // free interior edges whose opposite apex is strictly inside the circumcircle
  int missingConstraints = 0; // constrained edges absent from the mesh
};

[[nodiscard]] CdtLegality cdtLegality(const ConstrainedTriangulation &ct);

} // namespace leadline
