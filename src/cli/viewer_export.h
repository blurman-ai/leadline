#pragma once

#include "debug/probe.h"
#include "densify.h"

namespace leadline
{
struct SparseChart;
class Quantizer;
} // namespace leadline

namespace leadline::cli
{

// Emit the primary product surface first (the viewer's default-visible surface), then `canonical`
// as the explicit comparison alternative when the primary is not canonical. Layers are named from
// the registry method info, so a default flip moves the CLI and viewer together.
void emitViewerProductSurfaces(leadline::SceneProbe &probe, const leadline::SparseChart &chart,
                               const leadline::Quantizer &quant, leadline::surface::SurfaceMethod primary);

} // namespace leadline::cli
