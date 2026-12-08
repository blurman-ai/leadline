#pragma once

#include <iosfwd>
#include <string>

#include "debug/probe.h"
#include "params/provenance.h"

namespace leadline
{

// Serializes DebugScene (085) to pure JSON on any ostream.
void writeProbeJson(const DebugScene &scene, std::ostream &out, const OutputProvenance *provenance = nullptr);

// Serializes DebugScene (085) to JS file: window.LEADLINE_PROBE={...}, alongside viewer_data.js.
// Layers grouped by name (first-appearance order -> determinism); coordinates are world
// (probe does not round — originals exact). Viewer builds layer tree from this automatically.
void writeProbeJs(const DebugScene &scene, const std::string &path);

// Same format, but with arbitrary assignment LHS (gallery 106: one scene per chart in
// window.LEADLINE_GALLERY["<cell>"]). Old 2-arg path delegates here -> output byte-identical.
void writeProbeJs(const DebugScene &scene, const std::string &path, const std::string &assignLhs);

} // namespace leadline
