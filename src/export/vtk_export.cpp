#include "export/vtk_export.h"

#include <cstddef>
#include <fstream>
#include <vector>

namespace leadline
{

namespace
{

void writeHeader(std::ofstream &out, const char *title)
{
  out << "# vtk DataFile Version 3.0\n" << title << "\nASCII\n";
}

void writeScalar(std::ofstream &out, const char *name, const std::vector<double> &vals)
{
  out << "SCALARS " << name << " double 1\nLOOKUP_TABLE default\n";
  for (const double v : vals)
  {
    out << v << '\n';
  }
}

// CELLS + CELL_TYPES (VTK_TRIANGLE=5) for TIN triangles.
void writeCells(std::ofstream &out, const ViewerData &data)
{
  out << "CELLS " << data.tris.size() << ' ' << data.tris.size() * 4 << '\n';
  for (const std::array<int, 3> &t : data.tris)
  {
    out << "3 " << t[0] << ' ' << t[1] << ' ' << t[2] << '\n';
  }
  out << "CELL_TYPES " << data.tris.size() << '\n';
  for (std::size_t i = 0; i < data.tris.size(); ++i)
  {
    out << "5\n";
  }
}

void writeSurface(const ViewerData &data, const std::string &path)
{
  std::ofstream out(path);
  writeHeader(out, "leadline tin surface");
  out << "DATASET UNSTRUCTURED_GRID\nPOINTS " << data.surface.size() << " double\n";
  std::vector<double> zn;
  std::vector<double> zg;
  std::vector<double> cf;
  std::vector<double> evidence;
  for (const ViewerVertex &v : data.surface)
  {
    out << v.x << ' ' << v.y << " 0\n";
    zn.push_back(v.zNaive);
    zg.push_back(v.zGeo);
    cf.push_back(v.conf);
    evidence.push_back(static_cast<double>(v.evidence));
  }
  writeCells(out, data);
  out << "POINT_DATA " << data.surface.size() << '\n';
  writeScalar(out, "z_naive", zn);
  writeScalar(out, "z_geomorph", zg);
  writeScalar(out, "confidence", cf);
  writeScalar(out, "evidence", evidence);
  out << "CELL_DATA " << data.tris.size() << '\n';
  writeScalar(out, "slope_deg", data.triSlopeDeg);
  writeScalar(out, "aspect_deg", data.triAspectDeg);
  writeScalar(out, "confidence", data.triConfidence);
  writeScalar(out, "evidence", data.triEvidence);
}

void writeEdges(const ViewerData &data, const std::string &path)
{
  std::ofstream out(path);
  writeHeader(out, "leadline tin edges");
  out << "DATASET POLYDATA\nPOINTS " << data.tinNodes.size() << " double\n";
  for (const ViewerPt &p : data.tinNodes)
  {
    out << p[0] << ' ' << p[1] << " 0\n";
  }
  out << "LINES " << data.edges.size() << ' ' << data.edges.size() * 3 << '\n';
  for (const ViewerEdge &e : data.edges)
  {
    out << "2 " << e.a << ' ' << e.b << '\n';
  }
  out << "CELL_DATA " << data.edges.size() << "\nSCALARS edge_type int 1\nLOOKUP_TABLE default\n";
  for (const ViewerEdge &e : data.edges)
  {
    out << e.type << '\n';
  }
}

void writeTruth(const ViewerData &data, const std::string &path)
{
  std::ofstream out(path);
  writeHeader(out, "leadline truth");
  const GridSpec &s = data.truthSpec;
  out << "DATASET STRUCTURED_POINTS\nDIMENSIONS " << s.nx << ' ' << s.ny << " 1\n";
  out << "ORIGIN " << s.x0 << ' ' << s.y0 << " 0\nSPACING " << s.dx << ' ' << s.dy << " 1\n";
  out << "POINT_DATA " << data.truthZ.size() << '\n';
  writeScalar(out, "depth", data.truthZ);
}

// Assemble points/lines sparse into single POLYDATA: soundings -> VERTICES, contours/walls -> LINES.
struct SparseMesh
{
  std::vector<ViewerPt> pts;
  std::vector<double> val; // POINT_DATA: sounding depth / contour level / 0
  std::vector<std::vector<int>> lines;
  int nSound = 0;
};

void addWallLines(const ViewerData &data, SparseMesh &m)
{
  for (const std::vector<ViewerPt> &w : data.walls)
  {
    std::vector<int> line;
    for (const ViewerPt &p : w)
    {
      line.push_back(static_cast<int>(m.pts.size()));
      m.pts.push_back(p);
      m.val.push_back(0.0);
    }
    m.lines.push_back(std::move(line));
  }
}

SparseMesh buildSparse(const ViewerData &data)
{
  SparseMesh m;
  for (const ViewerSounding &s : data.soundings)
  {
    m.pts.push_back({s.x, s.y});
    m.val.push_back(s.depth);
  }
  m.nSound = static_cast<int>(m.pts.size());
  for (const ViewerSeg &c : data.contours)
  {
    const int i0 = static_cast<int>(m.pts.size());
    m.pts.push_back({c.ax, c.ay});
    m.pts.push_back({c.bx, c.by});
    m.val.push_back(c.level);
    m.val.push_back(c.level);
    m.lines.push_back({i0, i0 + 1});
  }
  addWallLines(data, m);
  return m;
}

void writeSparseGeometry(std::ofstream &out, const SparseMesh &m)
{
  out << "DATASET POLYDATA\nPOINTS " << m.pts.size() << " double\n";
  for (const ViewerPt &p : m.pts)
  {
    out << p[0] << ' ' << p[1] << " 0\n";
  }
  out << "VERTICES " << m.nSound << ' ' << m.nSound * 2 << '\n';
  for (int i = 0; i < m.nSound; ++i)
  {
    out << "1 " << i << '\n';
  }
  std::size_t lineInts = 0;
  for (const std::vector<int> &l : m.lines)
  {
    lineInts += l.size() + 1;
  }
  out << "LINES " << m.lines.size() << ' ' << lineInts << '\n';
  for (const std::vector<int> &l : m.lines)
  {
    out << l.size();
    for (const int id : l)
    {
      out << ' ' << id;
    }
    out << '\n';
  }
}

// feature: 0 sounding, 1 charted contour, 2 wall, 3 restored contour — cell order VERTICES, then LINES.
void writeSparseFeature(std::ofstream &out, const ViewerData &data, const SparseMesh &m)
{
  out << "CELL_DATA " << (m.nSound + static_cast<int>(m.lines.size()))
      << "\nSCALARS feature int 1\nLOOKUP_TABLE "
         "default\n";
  for (int i = 0; i < m.nSound; ++i)
  {
    out << "0\n";
  }
  for (std::size_t i = 0; i < data.contours.size(); ++i)
  {
    out << (data.contours[i].restored ? "3\n" : "1\n");
  }
  for (std::size_t i = 0; i < data.walls.size(); ++i)
  {
    out << "2\n";
  }
}

void writeSparse(const ViewerData &data, const std::string &path)
{
  const SparseMesh m = buildSparse(data);
  std::ofstream out(path);
  writeHeader(out, "leadline sparse chart");
  writeSparseGeometry(out, m);
  out << "POINT_DATA " << m.pts.size() << '\n';
  writeScalar(out, "value", m.val);
  writeSparseFeature(out, data, m);
}

} // namespace

void writeVtkBundle(const ViewerData &data, const std::string &outdir)
{
  writeSurface(data, outdir + "/tin_surface.vtk");
  writeEdges(data, outdir + "/tin_edges.vtk");
  writeTruth(data, outdir + "/truth.vtk");
  writeSparse(data, outdir + "/sparse.vtk");
}

} // namespace leadline
