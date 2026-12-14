#pragma once

#include <string>

#include "debug/probe.h"
#include "point.h"
#include "stage4_mesh.h"
#include "truth_field.h"

namespace leadline::cli
{

[[nodiscard]] leadline::Surface meshNaiveSurface(const leadline::Stage4Mesh &m, const std::string &name);
void emitMeshEdges(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m, const char *layer, const char *color);
void emitChartMap(leadline::SceneProbe &probe, const leadline::Stage4Mesh &m);
[[nodiscard]] leadline::Grid buildTruthDemGrid(const leadline::TruthField &truth, int stride);

} // namespace leadline::cli
