#include "export/viewer_json.h"

#include <cstddef>
#include <fstream>
#include <utility>

#include "cdt.h"
#include "contour_tin.h"
#include "predicates.h"
#include "tin_field.h"

namespace leadline
{

namespace
{

template <typename T> void emitArray(std::ofstream &out, const std::vector<T> &v)
{
  out << '[';
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    out << (i ? "," : "") << v[i];
  }
  out << ']';
}

// Per-вершинные скаляры поверхности (z naive/geomorph + confidence) как JSON-поля.
void emitVertexScalars(std::ofstream &out, const ViewerData &d)
{
  std::vector<double> zn;
  std::vector<double> zg;
  std::vector<double> zt;
  std::vector<double> cf;
  for (const ViewerVertex &v : d.surface)
  {
    zn.push_back(v.zNaive);
    zg.push_back(v.zGeo);
    zt.push_back(v.zThal);
    cf.push_back(v.conf);
  }
  out << "\"z_naive\":";
  emitArray(out, zn);
  out << ",\"z_geomorph\":";
  emitArray(out, zg);
  out << ",\"z_thalweg\":";
  emitArray(out, zt);
  out << ",\"confidence\":";
  emitArray(out, cf);
}

void emitSurface(std::ofstream &out, const ViewerData &d)
{
  out << "\"surface\":{\"vertices\":[";
  for (std::size_t i = 0; i < d.surface.size(); ++i)
  {
    out << (i ? "," : "") << '[' << d.surface[i].x << ',' << d.surface[i].y << ']';
  }
  out << "],\"triangles\":[";
  for (std::size_t i = 0; i < d.tris.size(); ++i)
  {
    const std::array<int, 3> &t = d.tris[i];
    out << (i ? "," : "") << '[' << t[0] << ',' << t[1] << ',' << t[2] << ']';
  }
  out << "],";
  emitVertexScalars(out, d);
  out << ",\"slope_deg\":"; // per-triangle (cell), параллельно triangles
  emitArray(out, d.triSlopeDeg);
  out << ",\"aspect_deg\":";
  emitArray(out, d.triAspectDeg);
  out << '}';
}

void emitEdges(std::ofstream &out, const ViewerData &d)
{
  out << "\"tin_nodes\":[";
  for (std::size_t i = 0; i < d.tinNodes.size(); ++i)
  {
    out << (i ? "," : "") << '[' << d.tinNodes[i][0] << ',' << d.tinNodes[i][1] << ']';
  }
  out << "],\"tin_node_z\":";
  emitArray(out, d.tinNodeZ);
  out << ",\"tin_edges\":[";
  for (std::size_t i = 0; i < d.edges.size(); ++i)
  {
    const ViewerEdge &e = d.edges[i];
    out << (i ? "," : "") << "{\"a\":" << e.a << ",\"b\":" << e.b << ",\"type\":" << e.type << '}';
  }
  out << ']';
}

void emitSparse(std::ofstream &out, const ViewerData &d)
{
  out << "\"sparse\":{\"contours\":[";
  for (std::size_t i = 0; i < d.contours.size(); ++i)
  {
    const ViewerSeg &c = d.contours[i];
    out << (i ? "," : "") << "{\"level\":" << c.level << ",\"a\":[" << c.ax << ',' << c.ay << "],\"b\":[" << c.bx << ','
        << c.by << "]}";
  }
  out << "],\"soundings\":[";
  for (std::size_t i = 0; i < d.soundings.size(); ++i)
  {
    const ViewerSounding &s = d.soundings[i];
    out << (i ? "," : "") << "{\"x\":" << s.x << ",\"y\":" << s.y << ",\"depth\":" << s.depth
        << ",\"support\":" << (s.support ? "true" : "false") << '}';
  }
  out << "],\"walls\":[";
  for (std::size_t w = 0; w < d.walls.size(); ++w)
  {
    out << (w ? "," : "") << '[';
    for (std::size_t i = 0; i < d.walls[w].size(); ++i)
    {
      out << (i ? "," : "") << '[' << d.walls[w][i][0] << ',' << d.walls[w][i][1] << ']';
    }
    out << ']';
  }
  out << "]}";
}

void emitTruth(std::ofstream &out, const ViewerData &d)
{
  const GridSpec &s = d.truthSpec;
  out << "\"truth\":{\"nx\":" << s.nx << ",\"ny\":" << s.ny << ",\"x0\":" << s.x0 << ",\"y0\":" << s.y0
      << ",\"dx\":" << s.dx << ",\"dy\":" << s.dy << ",\"z\":";
  emitArray(out, d.truthZ);
  out << '}';
}

// Display-меш как TinField выбранной поверхности (naive/geo) — чтобы прогнать продакшн contourLevel.
TinField displayTin(const Stage4Mesh &mesh, const ViewerData &d, bool useGeo)
{
  Triangulation t;
  std::vector<double> depth;
  for (const ViewerVertex &v : d.surface)
  {
    t.vertices.push_back(mesh.quant.toGrid(v.x, v.y));
    depth.push_back(useGeo ? v.zGeo : v.zNaive);
  }
  for (const std::array<int, 3> &tri : d.tris)
  {
    // Квантизация под-точек может сколлапсировать тонкий под-треугольник в коллинеарный —
    // contourLevel ассертит ненулевую площадь; такие грани изобате не дают, пропускаем.
    if (orient2d(t.vertices[static_cast<std::size_t>(tri[0])], t.vertices[static_cast<std::size_t>(tri[1])],
                 t.vertices[static_cast<std::size_t>(tri[2])]) != 0)
    {
      t.triangles.push_back(Triangle{tri[0], tri[1], tri[2]});
    }
  }
  return buildTinField(ConstrainedTriangulation{std::move(t), {}}, std::move(depth));
}

void emitGoldenLevel(std::ofstream &out, const Stage4Mesh &mesh, const TinField &tin, double level, const char *tag)
{
  const IsoLevel iso = contourLevel(tin, level);
  for (const IsoSeg &s : iso.segs)
  {
    out << tag << ' ' << level << ' ' << mesh.quant.toWorldX(static_cast<std::int64_t>(s.ax)) << ' '
        << mesh.quant.toWorldY(static_cast<std::int64_t>(s.ay)) << ' '
        << mesh.quant.toWorldX(static_cast<std::int64_t>(s.bx)) << ' '
        << mesh.quant.toWorldY(static_cast<std::int64_t>(s.by)) << '\n';
  }
}

} // namespace

void writeViewerJs(const ViewerData &d, const std::string &path, const char *varName, bool append)
{
  std::ofstream out(path, append ? (std::ios::out | std::ios::app) : std::ios::out);
  out << "window." << varName << "={";
  out << "\"caveat\":\"advisory reconstruction, NOT navigational depth\",";
  out << "\"bbox\":";
  emitArray(out, std::vector<double>(d.bbox.begin(), d.bbox.end()));
  out << ',';
  emitSurface(out, d);
  out << ',';
  emitEdges(out, d);
  out << ',';
  emitSparse(out, d);
  out << ',';
  emitTruth(out, d);
  out << "};\n";
}

void writeSectionGolden(const Stage4Mesh &mesh, const ViewerData &data, const std::vector<double> &levels,
                        const std::string &path)
{
  const TinField naive = displayTin(mesh, data, false);
  const TinField geo = displayTin(mesh, data, true);
  std::ofstream out(path);
  for (const double level : levels)
  {
    emitGoldenLevel(out, mesh, naive, level, "naive");
    emitGoldenLevel(out, mesh, geo, level, "geomorph");
  }
}

} // namespace leadline
