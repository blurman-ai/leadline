#pragma once

#include "point.h"
#include "tin_field.h"

namespace leadline
{

// Confidence field (§0.5): high at data, low in wide gaps between sparse constraints.
// C(q)=exp(−(d/dRef)²) ∈ (0,1], where d is distance to nearest face vertex (≈ nearest chart original),
// dRef is characteristic grid scale. At constraint (d=0) C=1. Sampled by same point-location as surface;
// feeds uncertainty visualization and routing (Stage 5). Source: Amante-Eakins 2016 (uncertainty grows
// away from data); form is calibrated composition (DECISIONS, stop-flag 031).

// Characteristic grid scale = mean face-edge length (for distance normalization).
[[nodiscard]] double referenceScale(const TinField &tin);

// Confidence at point q inside face.
[[nodiscard]] double confidenceAt(const TinField &tin, int face, Point q, double dRef);

} // namespace leadline
