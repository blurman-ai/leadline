#pragma once

#include <vector>

#include "cdt.h"
#include "dcel.h"
#include "tin_field.h"

namespace leadline
{

// Flat face = three vertices with EQUAL depth (one contour / one level). Integer comparison by
// depth-indices (NOT epsilon). Such a face carries no cross-section — draws false terrace/plateau and
// drainage dead-end (Ware 1998). depth aligned with tin.ct.mesh.vertices by indices.
[[nodiscard]] bool isFlatFace(const TinField &tin, int face);

// Count of flat faces in TIN. For measuring before/after correction.
[[nodiscard]] int flatFaceCount(const TinField &tin);

// Correction result: fixed TIN + summary. Vertices (originals) do NOT move — only the diagonal
// of the face pair changes (topology), depth by indices stays the same.
struct FlatCorrectResult
{
  TinField tin;
  int flatBefore = 0;
  int flatAfter = 0;
  int flips = 0; // number of diagonals flipped
};

// Flat face correction by edge-swap per Ware 1998 (formula, not code). For each flat face sharing
// a FREE (not constrained, not wall) edge with a NON-flat neighbor, flip the shared diagonal of the
// quadrilateral IF swap: (1) geometrically valid — quadrilateral strictly convex (exact orient2d,
// predicates.h); (2) removes the flat face — both new faces are non-flat. Swap criterion is NOT Delaunay:
// CDT is already Delaunay-valid, so Delaunay-flip (inCircle) would never fire; Ware intentionally deviates
// from Delaunay (data-dependent triangulation) to remove false terraces. Constrained/wall edges are
// immutable — NOT flipped. Closed flat "pockets" (no free edge to another level) are left untouched —
// that is §9/task 040 (Steiner); here the honest remainder. Deterministic: traversal by face/half-edge
// indices, fixed tie-break (smaller index).
[[nodiscard]] FlatCorrectResult correctFlatFaces(const TinField &tin);

} // namespace leadline
