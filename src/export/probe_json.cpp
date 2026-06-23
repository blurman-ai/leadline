#include "export/probe_json.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <fstream>
#include <map>
#include <vector>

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

// Минимальное экранирование строки для JSON (метки/имена контролируемы, но кавычки/слеш закрываем).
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

void emitVec3(std::ofstream &out, const Vec3 &v) { out << '[' << v[0] << ',' << v[1] << ',' << v[2] << ']'; }

void emitScalars(std::ofstream &out, const char *key, const std::vector<double> &v)
{
  out << ",\"" << key << "\":[";
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    out << (i ? "," : "") << v[i];
  }
  out << ']';
}

void emitSurface(std::ofstream &out, const Surface &s)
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
  emitScalars(out, "z_naive", s.zNaive);
  emitScalars(out, "z_geomorph", s.zGeo);
  emitScalars(out, "z_thalweg", s.zThal);
  emitScalars(out, "confidence", s.conf);
  emitScalars(out, "slope_deg", s.slopeDeg);
  emitScalars(out, "aspect_deg", s.aspectDeg);
  out << '}';
}

void emitPts(std::ofstream &out, const std::vector<Vec3> &pts)
{
  out << '[';
  for (std::size_t i = 0; i < pts.size(); ++i)
  {
    out << (i ? "," : "");
    emitVec3(out, pts[i]);
  }
  out << ']';
}

// Слои: группировка примитивов по имени слоя в порядке первого появления (детерминизм).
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

void emitLayer(std::ofstream &out, const Layer &ly)
{
  out << "{\"name\":\"" << esc(ly.name) << "\",\"stage\":\"" << esc(ly.stage) << "\",\"kind\":\"" << kindStr(ly.kind)
      << "\",\"prims\":[";
  for (std::size_t i = 0; i < ly.prims.size(); ++i)
  {
    const Primitive &p = *ly.prims[i];
    out << (i ? "," : "") << "{\"pts\":";
    emitPts(out, p.pts);
    out << ",\"color\":\"" << esc(p.color) << "\",\"size\":" << p.size << ",\"label\":\"" << esc(p.label) << "\"}";
  }
  out << "]}";
}

std::array<double, 6> sceneBbox(const DebugScene &scene)
{
  std::array<double, 6> b = {1e300, 1e300, -1e300, -1e300, 1e300, -1e300};
  const auto add = [&](const Vec3 &v)
  {
    b[0] = std::min(b[0], v[0]);
    b[1] = std::min(b[1], v[1]);
    b[2] = std::max(b[2], v[0]);
    b[3] = std::max(b[3], v[1]);
    b[4] = std::min(b[4], v[2]);
    b[5] = std::max(b[5], v[2]);
  };
  for (const Primitive &p : scene.prims)
  {
    for (const Vec3 &v : p.pts)
    {
      add(v);
    }
  }
  for (const Landmark &l : scene.landmarks)
  {
    add(l.at);
  }
  for (const Surface &s : scene.surfaces)
  {
    for (std::size_t i = 0; i < s.verts.size(); ++i)
    {
      add(Vec3{s.verts[i][0], s.verts[i][1], s.zNaive.empty() ? 0.0 : s.zNaive[i]});
    }
  }
  const bool empty = scene.prims.empty() && scene.landmarks.empty() && scene.surfaces.empty();
  return empty ? std::array<double, 6>{0, 0, 0, 0, 0, 0} : b;
}

} // namespace

void writeProbeJs(const DebugScene &scene, const std::string &path)
{
  std::ofstream out(path);
  const std::array<double, 6> b = sceneBbox(scene);
  out << "window.LEADLINE_PROBE={\"bbox\":[";
  for (std::size_t i = 0; i < b.size(); ++i)
  {
    out << (i ? "," : "") << b[i];
  }
  out << "],\"stages\":[";
  for (std::size_t i = 0; i < scene.stages.size(); ++i)
  {
    out << (i ? "," : "") << '"' << esc(scene.stages[i]) << '"';
  }
  out << "],\"landmarks\":[";
  for (std::size_t i = 0; i < scene.landmarks.size(); ++i)
  {
    const Landmark &l = scene.landmarks[i];
    out << (i ? "," : "") << "{\"name\":\"" << esc(l.name) << "\",\"at\":";
    emitVec3(out, l.at);
    out << ",\"radius\":" << l.radius << '}';
  }
  out << "],\"surfaces\":[";
  for (std::size_t i = 0; i < scene.surfaces.size(); ++i)
  {
    out << (i ? "," : "");
    emitSurface(out, scene.surfaces[i]);
  }
  out << "],\"layers\":[";
  const std::vector<Layer> layers = groupLayers(scene);
  for (std::size_t i = 0; i < layers.size(); ++i)
  {
    out << (i ? "," : "");
    emitLayer(out, layers[i]);
  }
  out << "]};\n";
}

} // namespace leadline
