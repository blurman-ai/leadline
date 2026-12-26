#pragma once

#include <optional>

#include "dcel.h"
#include "point.h"
#include "tin_face.h"

namespace leadline
{

// Localize face CONTAINING point q (grid coords), visibility-walk on DCEL using exact orient2d signs,
// start from startFace. Returns face index or -1 (q outside convex hull).
// Walk crosses any interior edges (including walls—they have twin); localization is purely geometric.
// Exclusion of wall zones is on the validation side (region mask), not here.
[[nodiscard]] int locateFace(const Dcel &dcel, Point q, int startFace);

// Barycentric P1-depth at q inside face: z = (Σ detᵢ·zᵢ)/det(face), numerators are exact __int128,
// one double division. At original vertex returns its depth EXACTLY (originals-exact).
// With slopes in the TIN the face is a cubic patch and this is the depth on the patch (#288): the one evaluator of the
// surface. A reader that takes the corners of a face for the whole of it reads another surface.
[[nodiscard]] double baryDepth(const TinField &tin, int face, Point q);

// Not deeper than any point of the face: its shallowest corner, or a bound of its patch.
[[nodiscard]] double leastDepth(const TinField &tin, int face);

// Same P1 depth on one raw triangle — for operators that read a live mesh that is not a TinField.
[[nodiscard]] double baryDepth(const P1Triangle &tri, Point q);

// Localize + sample P1-depth; nullopt if q outside hull.
[[nodiscard]] std::optional<double> sampleDepth(const TinField &tin, const Dcel &dcel, Point q, int startFace = 0);

} // namespace leadline
