#pragma once

#include <array>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

#include "evidence_class.h"

namespace leadline
{

// Vertex provenance transported with the mesh: charted source, inserted Steiner node, or restored
// depth-area-border node.
enum class GlbProvenance : std::uint8_t
{
  Original = 0,
  Inserted = 1,
  Restored = 2
};

// Indexed surface mesh in chart-local metres. `depth` is positive down, as in the pipeline;
// the glTF POSITION uses the glTF +Y-up convention POSITION=(east, -depth, -north). The raw
// positive-down depth also travels in the required `_DEPTH` vertex attribute, so transport does
// not depend on the display convention. `georef` is the chart GEOREF key/value payload verbatim.
struct GlbMesh
{
  std::vector<std::array<double, 2>> xy;
  std::vector<double> depth;
  std::vector<double> confidence;
  std::vector<double> support; // per vertex, without classes (#315)
  std::vector<GlbProvenance> provenance;
  std::vector<EvidenceClass> evidence;     // per vertex, #257
  std::vector<double> faceConfidence;      // per triangle
  std::vector<EvidenceClass> faceEvidence; // per triangle
  std::vector<std::array<std::uint32_t, 3>> triangles;
  std::string georef;
  std::string method;
  std::string paramsHash;
  std::size_t unknownQuaySides = 0;
};

// Binary glTF 2.0 (GLB) writer, no external dependency. Emits one indexed triangulated mesh with
// POSITION plus `_DEPTH`, `_CONFIDENCE`, `_PROVENANCE`, `_EVIDENCE`, `_SUPPORT` scalar attributes. glTF has no
// attributes per triangle: the primitive's extras name the accessors `faceConfidence` and `faceEvidence`, in triangle
// order. Throws invalid_argument for inconsistent attribute sizes or out-of-range indices.
void writeGlbMesh(const GlbMesh &mesh, std::ostream &out);

} // namespace leadline
