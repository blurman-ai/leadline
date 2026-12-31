#include "export/glb_writer.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <limits>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "export/json_util.h"

namespace leadline
{

namespace
{

constexpr std::uint32_t kGlbMagic = 0x46546c67; // "glTF"
constexpr std::uint32_t kGlbVersion = 2;
constexpr std::uint32_t kChunkJson = 0x4e4f534a; // "JSON"
constexpr std::uint32_t kChunkBin = 0x004e4942;  // "BIN\0"
constexpr std::uint32_t kComponentUbyte = 5121;
constexpr std::uint32_t kComponentUint = 5125;
constexpr std::uint32_t kComponentFloat = 5126;
constexpr std::uint32_t kTargetArrayBuffer = 34962;
constexpr std::uint32_t kTargetElementArrayBuffer = 34963;

void appendU32(std::vector<std::uint8_t> &out, std::uint32_t v)
{
  out.push_back(static_cast<std::uint8_t>(v));
  out.push_back(static_cast<std::uint8_t>(v >> 8));
  out.push_back(static_cast<std::uint8_t>(v >> 16));
  out.push_back(static_cast<std::uint8_t>(v >> 24));
}

void appendF32(std::vector<std::uint8_t> &out, float value)
{
  std::uint32_t bits = 0;
  static_assert(sizeof(bits) == sizeof(value), "float32 transport requires 32-bit float");
  std::memcpy(&bits, &value, sizeof(bits));
  appendU32(out, bits);
}

void writeU32(std::ostream &out, std::uint32_t v)
{
  const char bytes[4] = {static_cast<char>(v), static_cast<char>(v >> 8), static_cast<char>(v >> 16),
                         static_cast<char>(v >> 24)};
  out.write(bytes, 4);
}

std::size_t aligned4(std::size_t n) { return (n + 3) & ~std::size_t(3); }

void padBin4(std::vector<std::uint8_t> &out)
{
  while (out.size() % 4 != 0)
  {
    out.push_back(0);
  }
}

void validateMesh(const GlbMesh &mesh)
{
  if (mesh.xy.empty() || mesh.depth.size() != mesh.xy.size() || mesh.confidence.size() != mesh.xy.size() ||
      mesh.support.size() != mesh.xy.size() || mesh.provenance.size() != mesh.xy.size() ||
      mesh.evidence.size() != mesh.xy.size() || mesh.faceConfidence.size() != mesh.triangles.size() ||
      mesh.faceEvidence.size() != mesh.triangles.size())
  {
    throw std::invalid_argument("GLB mesh attribute sizes must equal the non-empty vertex and triangle counts");
  }
  for (const auto &t : mesh.triangles)
  {
    if (t[0] >= mesh.xy.size() || t[1] >= mesh.xy.size() || t[2] >= mesh.xy.size())
    {
      throw std::invalid_argument("GLB mesh triangle index out of range");
    }
  }
}

struct BinLayout
{
  std::size_t positions = 0;
  std::size_t depth = 0;
  std::size_t confidence = 0;
  std::size_t provenance = 0;
  std::size_t indices = 0;
  std::size_t evidence = 0;
  std::size_t faceConfidence = 0;
  std::size_t faceEvidence = 0;
  std::size_t support = 0;
  std::size_t byteLength = 0;
};

struct PositionData
{
  std::vector<std::uint8_t> bytes;
  std::array<float, 3> min;
  std::array<float, 3> max;
};

BinLayout layoutBin(const GlbMesh &mesh)
{
  BinLayout l;
  const std::size_t n = mesh.xy.size();
  l.positions = 0;
  l.depth = aligned4(l.positions + n * 12);
  l.confidence = aligned4(l.depth + n * 4);
  l.provenance = aligned4(l.confidence + n * 4);
  l.indices = aligned4(l.provenance + n);
  const std::size_t faces = mesh.triangles.size();
  l.evidence = l.indices + faces * 3 * 4;
  l.faceConfidence = aligned4(l.evidence + n);
  l.faceEvidence = l.faceConfidence + faces * 4;
  l.support = aligned4(l.faceEvidence + faces);
  l.byteLength = l.support + n * 4;
  return l;
}

PositionData buildPositions(const GlbMesh &mesh)
{
  PositionData out;
  out.min = {std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
  out.max = {std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(),
             std::numeric_limits<float>::lowest()};
  for (std::size_t i = 0; i < mesh.xy.size(); ++i)
  {
    const std::array<float, 3> p = {static_cast<float>(mesh.xy[i][0]), static_cast<float>(-mesh.depth[i]),
                                    static_cast<float>(-mesh.xy[i][1])};
    for (int k = 0; k < 3; ++k)
    {
      appendF32(out.bytes, p[static_cast<std::size_t>(k)]);
      out.min[static_cast<std::size_t>(k)] =
          std::min(out.min[static_cast<std::size_t>(k)], p[static_cast<std::size_t>(k)]);
      out.max[static_cast<std::size_t>(k)] =
          std::max(out.max[static_cast<std::size_t>(k)], p[static_cast<std::size_t>(k)]);
    }
  }
  return out;
}

void appendClasses(std::vector<std::uint8_t> &bin, const std::vector<EvidenceClass> &classes)
{
  for (const EvidenceClass v : classes)
  {
    bin.push_back(static_cast<std::uint8_t>(v));
  }
  padBin4(bin);
}

void appendFloats(std::vector<std::uint8_t> &bin, const std::vector<double> &values)
{
  for (const double v : values)
  {
    appendF32(bin, static_cast<float>(v));
  }
}

std::vector<std::uint8_t> buildBin(const GlbMesh &mesh, const BinLayout &l, const PositionData &positions)
{
  std::vector<std::uint8_t> bin = positions.bytes;
  bin.reserve(l.byteLength);
  padBin4(bin);
  appendFloats(bin, mesh.depth);
  appendFloats(bin, mesh.confidence);
  for (const GlbProvenance v : mesh.provenance)
  {
    bin.push_back(static_cast<std::uint8_t>(v));
  }
  padBin4(bin);
  for (const auto &t : mesh.triangles)
  {
    appendU32(bin, t[0]);
    appendU32(bin, t[1]);
    appendU32(bin, t[2]);
  }
  appendClasses(bin, mesh.evidence);
  appendFloats(bin, mesh.faceConfidence);
  appendClasses(bin, mesh.faceEvidence);
  appendFloats(bin, mesh.support);
  if (bin.size() != l.byteLength)
  {
    throw std::logic_error("GLB binary layout size mismatch");
  }
  return bin;
}

std::string minMaxJson(const PositionData &positions)
{
  std::ostringstream out;
  out << std::setprecision(9);
  out << "\"min\":[" << positions.min[0] << ',' << positions.min[1] << ',' << positions.min[2] << "],\"max\":["
      << positions.max[0] << ',' << positions.max[1] << ',' << positions.max[2] << ']';
  return out.str();
}

void appendViewJson(std::ostringstream &json, std::size_t offset, std::size_t length, std::uint32_t target)
{
  json << "{\"buffer\":0,\"byteOffset\":" << offset << ",\"byteLength\":" << length << ",\"target\":" << target << '}';
}

void appendAssetExtras(std::ostringstream &json, const GlbMesh &mesh)
{
  json << "\"advisory\":\"advisory reconstruction, NOT navigational depth\",\"coordinate_system\":\"chart-local "
          "metres; POSITION=(east,-depth,-north); _DEPTH is positive down\"";
  if (mesh.unknownQuaySides != 0)
    json << ",\"unknownQuaySides\":" << mesh.unknownQuaySides;
  if (!mesh.georef.empty())
  {
    json << ",\"georef\":\"" << jsonEscape(mesh.georef) << "\"";
  }
  if (!mesh.method.empty())
  {
    json << ",\"method\":\"" << jsonEscape(mesh.method) << "\"";
  }
  if (!mesh.paramsHash.empty())
  {
    json << ",\"params_hash\":\"" << jsonEscape(mesh.paramsHash) << "\"";
  }
}

void appendViewsJson(std::ostringstream &json, const BinLayout &l, std::size_t n, std::size_t indexCount)
{
  appendViewJson(json, l.positions, n * 12, kTargetArrayBuffer);
  json << ',';
  appendViewJson(json, l.depth, n * 4, kTargetArrayBuffer);
  json << ',';
  appendViewJson(json, l.confidence, n * 4, kTargetArrayBuffer);
  json << ',';
  appendViewJson(json, l.provenance, n, kTargetArrayBuffer);
  json << ',';
  appendViewJson(json, l.indices, indexCount * 4, kTargetElementArrayBuffer);
  json << ',';
  appendViewJson(json, l.evidence, n, kTargetArrayBuffer);
  json << ",{\"buffer\":0,\"byteOffset\":" << l.faceConfidence << ",\"byteLength\":" << indexCount / 3 * 4
       << "},{\"buffer\":0,\"byteOffset\":" << l.faceEvidence << ",\"byteLength\":" << indexCount / 3 << "},";
  appendViewJson(json, l.support, n * 4, kTargetArrayBuffer);
}

void appendScalarAccessorsJson(std::ostringstream &json, std::size_t n, std::size_t indexCount)
{
  json << ",{\"bufferView\":1,\"byteOffset\":0,\"componentType\":" << kComponentFloat << ",\"count\":" << n
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":2,\"byteOffset\":0,\"componentType\":" << kComponentFloat << ",\"count\":" << n
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":3,\"byteOffset\":0,\"componentType\":" << kComponentUbyte << ",\"count\":" << n
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":4,\"byteOffset\":0,\"componentType\":" << kComponentUint << ",\"count\":" << indexCount
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":5,\"byteOffset\":0,\"componentType\":" << kComponentUbyte << ",\"count\":" << n
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":6,\"byteOffset\":0,\"componentType\":" << kComponentFloat << ",\"count\":" << indexCount / 3
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":7,\"byteOffset\":0,\"componentType\":" << kComponentUbyte << ",\"count\":" << indexCount / 3
       << ",\"type\":\"SCALAR\"}";
  json << ",{\"bufferView\":8,\"byteOffset\":0,\"componentType\":" << kComponentFloat << ",\"count\":" << n
       << ",\"type\":\"SCALAR\"}";
}

std::string buildJson(const GlbMesh &mesh, const BinLayout &l, const PositionData &positions)
{
  const std::size_t n = mesh.xy.size();
  const std::size_t indexCount = mesh.triangles.size() * 3;
  std::ostringstream json;
  json << "{\"asset\":{\"version\":\"2.0\",\"generator\":\"leadline\",\"extras\":{";
  appendAssetExtras(json, mesh);
  json << "}},\"scene\":0,\"scenes\":[{\"nodes\":[0]}],\"nodes\":[{\"mesh\":0}],"
          "\"buffers\":[{\"byteLength\":"
       << l.byteLength << "}],\"bufferViews\":[";
  appendViewsJson(json, l, n, indexCount);
  json << "],\"accessors\":[";
  json << "{\"bufferView\":0,\"byteOffset\":0,\"componentType\":" << kComponentFloat << ",\"count\":" << n
       << ",\"type\":\"VEC3\"," << minMaxJson(positions) << '}';
  appendScalarAccessorsJson(json, n, indexCount);
  json << "],\"meshes\":[{\"primitives\":[{\"attributes\":{\"POSITION\":0,\"_DEPTH\":1,\"_CONFIDENCE\":2,"
          "\"_PROVENANCE\":3,\"_EVIDENCE\":5,\"_SUPPORT\":8},\"indices\":4,\"mode\":4,"
          "\"extras\":{\"faceConfidence\":6,\"faceEvidence\":7,"
          "\"evidenceClasses\":[\"assumed\",\"bounded\",\"measured\",\"land\"]}}]}]}";
  return json.str();
}

void writeChunk(std::ostream &out, std::uint32_t type, const void *data, std::size_t size, char pad)
{
  const std::size_t padded = aligned4(size);
  writeU32(out, static_cast<std::uint32_t>(padded));
  writeU32(out, type);
  out.write(static_cast<const char *>(data), static_cast<std::streamsize>(size));
  for (std::size_t i = size; i < padded; ++i)
  {
    out.write(&pad, 1);
  }
}

} // namespace

void writeGlbMesh(const GlbMesh &mesh, std::ostream &out)
{
  validateMesh(mesh);
  const BinLayout l = layoutBin(mesh);
  const PositionData positions = buildPositions(mesh);
  const std::vector<std::uint8_t> bin = buildBin(mesh, l, positions);
  const std::string json = buildJson(mesh, l, positions);
  const std::size_t total = 12 + 8 + aligned4(json.size()) + 8 + aligned4(bin.size());
  writeU32(out, kGlbMagic);
  writeU32(out, kGlbVersion);
  writeU32(out, static_cast<std::uint32_t>(total));
  writeChunk(out, kChunkJson, json.data(), json.size(), ' ');
  writeChunk(out, kChunkBin, bin.data(), bin.size(), 0);
}

} // namespace leadline
