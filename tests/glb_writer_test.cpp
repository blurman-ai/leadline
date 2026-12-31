#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "cdt.h"
#include "export/glb_writer.h"
#include "params/param_schema.h"
#include "test_harness.h"

namespace
{

using leadline::EvidenceClass;
using leadline::GlbMesh;
using leadline::GlbProvenance;
using leadline::params::JsonValue;

std::uint32_t readU32(const std::string &s, std::size_t at)
{
  return static_cast<std::uint32_t>(static_cast<unsigned char>(s[at])) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 1])) << 8) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 2])) << 16) |
         (static_cast<std::uint32_t>(static_cast<unsigned char>(s[at + 3])) << 24);
}

float readF32(const std::string &s, std::size_t at)
{
  const std::uint32_t bits = readU32(s, at);
  float out = 0.0F;
  std::memcpy(&out, &bits, sizeof(out));
  return out;
}

struct ParsedGlb
{
  std::string json;
  std::string bin;
};

void requireContainer(bool ok, const char *what)
{
  if (!ok)
  {
    throw std::runtime_error(what);
  }
}

ParsedGlb parseGlb(const std::string &bytes)
{
  requireContainer(bytes.size() >= 12, "short GLB header");
  requireContainer(readU32(bytes, 0) == 0x46546c67U, "bad GLB magic");
  requireContainer(readU32(bytes, 4) == 2, "bad GLB version");
  requireContainer(readU32(bytes, 8) == bytes.size(), "bad GLB length");
  const std::uint32_t jsonLen = readU32(bytes, 12);
  requireContainer(readU32(bytes, 16) == 0x4e4f534aU, "missing JSON chunk");
  const std::size_t binHeader = 20 + jsonLen;
  requireContainer(binHeader + 8 <= bytes.size(), "short BIN chunk header");
  const std::uint32_t binLen = readU32(bytes, binHeader);
  requireContainer(readU32(bytes, binHeader + 4) == 0x004e4942U, "missing BIN chunk");
  requireContainer(binHeader + 8 + binLen <= bytes.size(), "short BIN chunk");
  return {bytes.substr(20, jsonLen), bytes.substr(binHeader + 8, binLen)};
}

const JsonValue &member(const JsonValue &v, const char *key) { return v.object.at(key); }

const JsonValue &accessor(const JsonValue &root, int index)
{
  return member(root, "accessors").array[static_cast<std::size_t>(index)];
}

std::size_t accessorOffset(const JsonValue &root, int index)
{
  const JsonValue &a = accessor(root, index);
  const int view = static_cast<int>(member(a, "bufferView").number);
  const JsonValue &bv = member(root, "bufferViews").array[static_cast<std::size_t>(view)];
  return static_cast<std::size_t>(member(bv, "byteOffset").number + member(a, "byteOffset").number);
}

GlbMesh tinMesh()
{
  const leadline::Triangulation tin = leadline::delaunay(
      {leadline::Point{0, 0}, leadline::Point{1000, 0}, leadline::Point{1000, 700}, leadline::Point{0, 700}});
  GlbMesh mesh;
  for (const leadline::Point &p : tin.vertices)
  {
    mesh.xy.push_back({static_cast<double>(p.x), static_cast<double>(p.y)});
  }
  mesh.depth = {12.5, 15.25, 18.75, 10.5};
  mesh.confidence = {1.0, 0.75, 0.5, 0.25};
  mesh.support = {1.0, 0.6, 0.3, 0.0};
  mesh.provenance = {GlbProvenance::Original, GlbProvenance::Original, GlbProvenance::Inserted,
                     GlbProvenance::Restored};
  mesh.evidence = {EvidenceClass::Measured, EvidenceClass::Bounded, EvidenceClass::Assumed, EvidenceClass::Land};
  mesh.faceConfidence = {0.9, 0.2};
  mesh.faceEvidence = {EvidenceClass::Bounded, EvidenceClass::Assumed};
  for (const leadline::Triangle &t : tin.triangles)
  {
    mesh.triangles.push_back(
        {static_cast<std::uint32_t>(t.a), static_cast<std::uint32_t>(t.b), static_cast<std::uint32_t>(t.c)});
  }
  mesh.georef = "lon0=1450000000 lat0=-389788885 mx=87132.705553114691 my=111320";
  mesh.method = "canonical";
  mesh.paramsHash = "0123456789abcdef";
  return mesh;
}

std::string writeToString(const GlbMesh &mesh)
{
  std::ostringstream out;
  writeGlbMesh(mesh, out);
  return out.str();
}

bool near(float a, double b) { return std::fabs(static_cast<double>(a) - b) < 1e-5; }

} // namespace

// Golden round-trip: indexed topology and per-vertex transport attributes of the TIN survive the GLB container.
LL_TEST(glb_roundtrip_equals_tin)
{
  const GlbMesh mesh = tinMesh();
  const std::string bytes = writeToString(mesh);
  const ParsedGlb glb = parseGlb(bytes);
  const JsonValue root = leadline::params::parseJson(glb.json);
  const JsonValue &attrs = member(member(member(root, "meshes").array[0], "primitives").array[0], "attributes");
  for (const char *key : {"POSITION", "_DEPTH", "_CONFIDENCE", "_PROVENANCE", "_EVIDENCE", "_SUPPORT"})
  {
    CHECK(attrs.object.count(key) == 1);
  }
  const std::size_t posAt = accessorOffset(root, 0);
  for (std::size_t i = 0; i < mesh.xy.size(); ++i)
  {
    CHECK(near(readF32(glb.bin, posAt + i * 12), mesh.xy[i][0]));
    CHECK(near(readF32(glb.bin, posAt + i * 12 + 4), -mesh.depth[i]));
    CHECK(near(readF32(glb.bin, posAt + i * 12 + 8), -mesh.xy[i][1]));
  }
  const std::size_t depthAt = accessorOffset(root, 1);
  const std::size_t confAt = accessorOffset(root, 2);
  const std::size_t provAt = accessorOffset(root, 3);
  for (std::size_t i = 0; i < mesh.xy.size(); ++i)
  {
    CHECK(near(readF32(glb.bin, depthAt + i * 4), mesh.depth[i]));
    CHECK(near(readF32(glb.bin, confAt + i * 4), mesh.confidence[i]));
    CHECK(static_cast<unsigned char>(glb.bin[provAt + i]) == static_cast<unsigned char>(mesh.provenance[i]));
  }
  const std::size_t supportAt = accessorOffset(root, static_cast<std::size_t>(member(attrs, "_SUPPORT").number));
  for (std::size_t i = 0; i < mesh.xy.size(); ++i)
    CHECK(near(readF32(glb.bin, supportAt + i * 4), mesh.support[i]));
  const std::size_t indicesAt = accessorOffset(root, 4);
  for (std::size_t i = 0; i < mesh.triangles.size(); ++i)
  {
    for (std::size_t k = 0; k < 3; ++k)
    {
      CHECK(readU32(glb.bin, indicesAt + (i * 3 + k) * 4) == mesh.triangles[i][k]);
    }
  }
  const JsonValue &perFace = member(member(member(root, "meshes").array[0], "primitives").array[0], "extras");
  const std::size_t evidenceAt = accessorOffset(root, 5);
  const std::size_t faceConfAt =
      accessorOffset(root, static_cast<std::size_t>(member(perFace, "faceConfidence").number));
  const std::size_t faceClassAt =
      accessorOffset(root, static_cast<std::size_t>(member(perFace, "faceEvidence").number));
  for (std::size_t i = 0; i < mesh.xy.size(); ++i)
  {
    CHECK(static_cast<unsigned char>(glb.bin[evidenceAt + i]) == static_cast<unsigned char>(mesh.evidence[i]));
  }
  REQUIRE(mesh.triangles.size() == 2);
  for (std::size_t i = 0; i < 2; ++i)
  {
    CHECK(near(readF32(glb.bin, faceConfAt + i * 4), mesh.faceConfidence[i]));
    CHECK(static_cast<unsigned char>(glb.bin[faceClassAt + i]) == static_cast<unsigned char>(mesh.faceEvidence[i]));
  }
  const JsonValue &extras = member(member(root, "asset"), "extras");
  CHECK(member(extras, "georef").string == mesh.georef);
  CHECK(member(extras, "method").string == mesh.method);
  CHECK(member(extras, "params_hash").string == mesh.paramsHash);
  CHECK(member(extras, "advisory").string.find("NOT navigational depth") != std::string::npos);
}

LL_TEST(glb_output_is_deterministic)
{
  const GlbMesh mesh = tinMesh();
  CHECK(writeToString(mesh) == writeToString(mesh));
}

LL_TEST(glb_rejects_inconsistent_mesh)
{
  GlbMesh mesh = tinMesh();
  mesh.confidence.pop_back();
  bool caught = false;
  try
  {
    (void)writeToString(mesh);
  }
  catch (const std::invalid_argument &)
  {
    caught = true;
  }
  CHECK(caught);

  mesh = tinMesh();
  mesh.triangles[0][1] = 99;
  caught = false;
  try
  {
    (void)writeToString(mesh);
  }
  catch (const std::invalid_argument &)
  {
    caught = true;
  }
  CHECK(caught);
}
