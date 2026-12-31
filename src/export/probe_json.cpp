#include "export/probe_json.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <map>
#include <ostream>
#include <stdexcept>
#include <vector>

#include "export/json_util.h"

namespace leadline
{

namespace
{

const char *kindStr(Kind k)
{
  switch (k)
  {
  case Kind::Points:
    return "points";
  case Kind::Line:
    return "line";
  case Kind::Polyline:
    return "polyline";
  case Kind::Arrow:
    return "arrow";
  case Kind::Faces:
    return "faces";
  case Kind::Label:
    return "label";
  }
  return "points";
}

// Minimal string escaping for JSON (labels/names are controlled, but quote/slash guarded).
std::string esc(const std::string &s)
{
  std::string out;
  for (const char c : s)
  {
    if (c == '"' || c == '\\')
    {
      out.push_back('\\');
    }
    out.push_back(c);
  }
  return out;
}

void emitVec3(std::ostream &out, const Vec3 &v) { out << '[' << v[0] << ',' << v[1] << ',' << v[2] << ']'; }

void emitScalars(std::ostream &out, const char *key, const std::vector<double> &v)
{
  out << ",\"" << key << "\":";
  emitJsonArray(out, v);
}

void emitSupport(std::ostream &out, const Surface &s)
{
  if (s.support.empty())
  {
    return;
  }
  if (s.support.size() != s.verts.size())
  {
    throw std::logic_error("surface support is not aligned with vertices");
  }
  emitScalars(out, "_SUPPORT", s.support);
  out << ",\"_SUPPORT_MIDPOINTS\":[";
  for (std::size_t i = 0; i < s.supportMidpoints.size(); ++i)
  {
    const SupportMidpoint &m = s.supportMidpoints[i];
    out << (i ? "," : "") << '[' << m.a << ',' << m.b << ',' << m.support << ']';
  }
  out << ']';
}

void emitConfidence(std::ostream &out, const Surface &s)
{
  if (!s.confidence.empty())
  {
    if (s.confidence.size() != s.verts.size())
    {
      throw std::logic_error("surface confidence is not aligned with vertices");
    }
    emitScalars(out, "_CONFIDENCE", s.confidence);
  }
  emitSupport(out, s);
  if (!s.faceConfidence.empty())
  {
    if (s.evidence.size() != s.verts.size() || s.faceConfidence.size() != s.tris.size() ||
        s.faceEvidence.size() != s.tris.size())
    {
      throw std::logic_error("surface evidence is not aligned with the mesh");
    }
    emitScalars(out, "_EVIDENCE", s.evidence);
    emitScalars(out, "_FACE_CONFIDENCE", s.faceConfidence);
    emitScalars(out, "_FACE_EVIDENCE", s.faceEvidence);
  }
}

void emitSurface(std::ostream &out, const Surface &s)
{
  out << "{\"name\":\"" << esc(s.name) << "\",\"stage\":\"" << esc(s.stage) << "\",\"vertices\":[";
  for (std::size_t i = 0; i < s.verts.size(); ++i)
  {
    out << (i ? "," : "") << '[' << s.verts[i][0] << ',' << s.verts[i][1] << ']';
  }
  out << "],\"triangles\":[";
  for (std::size_t i = 0; i < s.tris.size(); ++i)
  {
    out << (i ? "," : "") << '[' << s.tris[i][0] << ',' << s.tris[i][1] << ',' << s.tris[i][2] << ']';
  }
  out << ']';
  emitScalars(out, "z", s.z);
  emitConfidence(out, s);
  if (!s.color.empty()) // omitted when unset -> viewer keeps its depth colouring, scenes unchanged
  {
    out << ",\"color\":\"" << esc(s.color) << '"';
  }
  out << '}';
}

void emitGrid(std::ostream &out, const Grid &g)
{
  out << "{\"name\":\"" << esc(g.name) << "\",\"stage\":\"" << esc(g.stage) << "\",\"nx\":" << g.nx
      << ",\"ny\":" << g.ny << ",\"x0\":" << g.x0 << ",\"y0\":" << g.y0 << ",\"dx\":" << g.dx << ",\"dy\":" << g.dy
      << ",\"z\":[";
  for (std::size_t i = 0; i < g.z.size(); ++i)
  {
    out << (i ? "," : "") << g.z[i];
  }
  out << "]}";
}

void emitPts(std::ostream &out, const std::vector<Vec3> &pts)
{
  out << '[';
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    out << (i ? "," : "");
    emitVec3(out, pts[i]);
  }
  out << ']';
}

// Layers: group primitives by layer name in order of first appearance (determinism).
struct Layer
{
  std::string name;
  std::string stage;
  Kind kind;
  std::vector<const Primitive *> prims;
};

std::vector<Layer> groupLayers(const DebugScene &scene)
{
  std::vector<Layer> layers;
  std::map<std::string, std::size_t> index;
  for (const Primitive &p : scene.prims)
  {
    auto it = index.find(p.layer);
    if (it == index.end())
    {
      index.emplace(p.layer, layers.size());
      layers.push_back(Layer{p.layer, p.stage, p.kind, {&p}});
    }
    else
    {
      layers[it->second].prims.push_back(&p);
    }
  }
  return layers;
}

void emitSegmentConfidence(std::ostream &out, const Primitive &p)
{
  const SegmentConfidence &c = p.confidence;
  if (c.mean.empty())
  {
    return;
  }
  if (2 * c.mean.size() != p.pts.size() || c.min.size() != c.mean.size() || c.evidence.size() != c.mean.size())
  {
    throw std::logic_error("confidence is not aligned with the segments");
  }
  emitScalars(out, "_CONFIDENCE", c.mean);
  emitScalars(out, "_MIN_CONFIDENCE", c.min);
  emitScalars(out, "_EVIDENCE", c.evidence);
}

void emitLayer(std::ostream &out, const Layer &ly)
{
  out << "{\"name\":\"" << esc(ly.name) << "\",\"stage\":\"" << esc(ly.stage) << "\",\"kind\":\"" << kindStr(ly.kind)
      << "\",\"prims\":[";
  for (std::size_t i = 0; i < ly.prims.size(); ++i)
  {
    const Primitive &p = *ly.prims[i];
    out << (i ? "," : "") << "{\"pts\":";
    emitPts(out, p.pts);
    out << ",\"color\":\"" << esc(p.color) << "\",\"size\":" << p.size << ",\"label\":\"" << esc(p.label) << '"';
    emitSegmentConfidence(out, p);
    out << '}';
  }
  out << "]}";
}

void addToBbox(std::array<double, 6> &b, const Vec3 &v)
{
  b[0] = std::min(b[0], v[0]);
  b[1] = std::min(b[1], v[1]);
  b[2] = std::max(b[2], v[0]);
  b[3] = std::max(b[3], v[1]);
  b[4] = std::min(b[4], v[2]);
  b[5] = std::max(b[5], v[2]);
}

void addGridsToBbox(std::array<double, 6> &b, const std::vector<Grid> &grids)
{
  for (const Grid &g : grids)
  {
    for (int j = 0; j < g.ny; ++j)
    {
      for (int i = 0; i < g.nx; ++i)
      {
        addToBbox(b, Vec3{g.x0 + i * g.dx, g.y0 + j * g.dy, g.z[static_cast<std::size_t>(j * g.nx + i)]});
      }
    }
  }
}

std::array<double, 6> sceneBbox(const DebugScene &scene)
{
  std::array<double, 6> b = {1e300, 1e300, -1e300, -1e300, 1e300, -1e300};
  for (const Primitive &p : scene.prims)
  {
    for (const Vec3 &v : p.pts)
    {
      addToBbox(b, v);
    }
  }
  for (const Landmark &l : scene.landmarks)
  {
    addToBbox(b, l.at);
  }
  for (const Surface &s : scene.surfaces)
  {
    for (std::size_t i = 0; i < s.verts.size(); ++i)
    {
      addToBbox(b, Vec3{s.verts[i][0], s.verts[i][1], s.z.empty() ? 0.0 : s.z[i]});
    }
  }
  addGridsToBbox(b, scene.grids);
  const bool empty = scene.prims.empty() && scene.landmarks.empty() && scene.surfaces.empty() && scene.grids.empty();
  return empty ? std::array<double, 6>{0, 0, 0, 0, 0, 0} : b;
}

void writeBbox(std::ostream &out, const std::array<double, 6> &b)
{
  out << "\"bbox\":[";
  for (std::size_t i = 0; i < b.size(); ++i)
  {
    out << (i ? "," : "") << b[i];
  }
  out << "]";
}

void writeStages(std::ostream &out, const DebugScene &scene)
{
  out << ",\"stages\":[";
  for (std::size_t i = 0; i < scene.stages.size(); ++i)
  {
    out << (i ? "," : "") << '"' << esc(scene.stages[i]) << '"';
  }
  out << "]";
}

void writeLandmarks(std::ostream &out, const DebugScene &scene)
{
  out << ",\"landmarks\":[";
  for (std::size_t i = 0; i < scene.landmarks.size(); ++i)
  {
    const Landmark &l = scene.landmarks[i];
    out << (i ? "," : "") << "{\"name\":\"" << esc(l.name) << "\",\"at\":";
    emitVec3(out, l.at);
    out << ",\"radius\":" << l.radius << '}';
  }
  out << "]";
}

void writeSurfaces(std::ostream &out, const DebugScene &scene)
{
  out << ",\"surfaces\":[";
  for (std::size_t i = 0; i < scene.surfaces.size(); ++i)
  {
    out << (i ? "," : "");
    emitSurface(out, scene.surfaces[i]);
  }
  out << "]";
}

void writeGrids(std::ostream &out, const DebugScene &scene)
{
  out << ",\"grids\":[";
  for (std::size_t i = 0; i < scene.grids.size(); ++i)
  {
    out << (i ? "," : "");
    emitGrid(out, scene.grids[i]);
  }
  out << "]";
}

void writeLayers(std::ostream &out, const DebugScene &scene)
{
  out << ",\"layers\":[";
  const std::vector<Layer> layers = groupLayers(scene);
  for (std::size_t i = 0; i < layers.size(); ++i)
  {
    out << (i ? "," : "");
    emitLayer(out, layers[i]);
  }
  out << "]";
}

} // namespace

void writeProbeJson(const DebugScene &scene, std::ostream &out, const OutputProvenance *provenance)
{
  out << "{";
  if (provenance != nullptr)
  {
    out << "\"provenance\":{\"method\":\"" << esc(provenance->method) << "\",\"params_hash\":\""
        << esc(provenance->paramsHash) << "\",\"git_describe\":\"" << esc(provenance->gitDescribe) << "\"},";
  }
  writeBbox(out, sceneBbox(scene));
  writeStages(out, scene);
  writeLandmarks(out, scene);
  writeSurfaces(out, scene);
  writeGrids(out, scene);
  writeLayers(out, scene);
  out << "}";
}

void writeProbeJs(const DebugScene &scene, const std::string &path, const std::string &assignLhs)
{
  std::ofstream out(path);
  out << assignLhs << "=";
  writeProbeJson(scene, out);
  out << ";\n";
}

void writeProbeJs(const DebugScene &scene, const std::string &path)
{
  writeProbeJs(scene, path, "window.LEADLINE_PROBE");
}

} // namespace leadline
