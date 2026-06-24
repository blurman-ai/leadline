#include "chart.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>

#include "contour_generalize.h"

namespace leadline
{

DeparePolygon buildDepare(const TruthField &field, double zmin, double zmax, const Quantizer &quant)
{
  DeparePolygon dep;
  dep.zmin = zmin;
  dep.zmax = zmax;
  const std::vector<Segment> lo = extractLevel(field, zmin, quant);
  const std::vector<Segment> hi = extractLevel(field, zmax, quant);
  dep.boundary.insert(dep.boundary.end(), lo.begin(), lo.end());
  dep.boundary.insert(dep.boundary.end(), hi.begin(), hi.end());
  return dep;
}

Wall buildWall(const SeabedParams &params, const Quantizer &quant)
{
  // Плотная полилиния вдоль причала: узлы стены должны быть ЧАЩЕ соундингов, иначе грани у стены —
  // длинные сливеры и сторона-зависимый z-дубль (054) усредняется в наив. Реальная стена в чарте
  // тоже плотная (вершины по причалу). Шаг ~20 м.
  Wall wall;
  const double step = 20.0;
  const int n = std::max(1, static_cast<int>(std::round((params.wallY1 - params.wallY0) / step)));
  for (int i = 0; i <= n; ++i)
  {
    const double y = params.wallY0 + (params.wallY1 - params.wallY0) * static_cast<double>(i) / n;
    wall.line.push_back(quant.toGrid(params.wallX, y));
  }
  return wall;
}

SparseChart buildSparseChart(const TruthField &field, const Quantizer &quant, const ChartBuildOptions &opts)
{
  SparseChart chart;
  chart.scale = quant.scale();
  chart.originX = quant.originX();
  chart.originY = quant.originY();
  chart.contours = extractContours(field, opts.levels, quant, opts.breakLines);
  if (opts.targetScaleDenom > 0.0)
  {
    // ε[grid] = 0.3 мм × знаменатель масштаба × (units/m). 0.3 мм — нижняя граница IHO S-4.
    constexpr double kGeneralizeMm = 0.3;
    // У break-lines держим полную плотность контура в радиусе ~25 м (≈ шаг узлов стены), иначе
    // длинное ребро вдоль констрейнта рождает сливер (JOURNEY §59).
    constexpr double kBreakLineProtectMeters = 25.0;
    const double epsMeters = kGeneralizeMm * 1e-3 * opts.targetScaleDenom;
    const auto epsGrid = static_cast<std::int64_t>(std::llround(epsMeters * quant.scale()));
    const auto protectGrid = static_cast<std::int64_t>(std::llround(kBreakLineProtectMeters * quant.scale()));
    for (Contour &c : chart.contours)
    {
      c = generalizeContour(c, epsGrid, opts.protectLines, protectGrid);
    }
  }
  chart.soundings = sampleSoundings(field, opts.soundingStep, quant);
  chart.depare.push_back(buildDepare(field, opts.depareZmin, opts.depareZmax, quant));
  return chart;
}

namespace
{

void writeSegments(std::ofstream &out, const std::vector<Segment> &segs)
{
  for (const Segment &s : segs)
  {
    out << s.a.x << ' ' << s.a.y << ' ' << s.b.x << ' ' << s.b.y << '\n';
  }
}

std::vector<Segment> readSegments(std::ifstream &in, std::size_t n)
{
  std::vector<Segment> segs(n);
  for (std::size_t k = 0; k < n; ++k)
  {
    in >> segs[k].a.x >> segs[k].a.y >> segs[k].b.x >> segs[k].b.y;
  }
  return segs;
}

void readContourBlock(std::ifstream &in, SparseChart &chart)
{
  double level = 0.0;
  std::size_t n = 0;
  in >> level >> n;
  chart.contours.push_back(Contour{level, readSegments(in, n)});
}

void readSoundingBlock(std::ifstream &in, SparseChart &chart)
{
  std::size_t n = 0;
  in >> n;
  for (std::size_t k = 0; k < n; ++k)
  {
    Sounding s;
    in >> s.pos.x >> s.pos.y >> s.depth;
    chart.soundings.push_back(s);
  }
}

void readDepareBlock(std::ifstream &in, SparseChart &chart)
{
  double zmin = 0.0;
  double zmax = 0.0;
  std::size_t n = 0;
  in >> zmin >> zmax >> n;
  DeparePolygon d;
  d.zmin = zmin;
  d.zmax = zmax;
  d.boundary = readSegments(in, n);
  chart.depare.push_back(d);
}

void readLandBlock(std::ifstream &in, SparseChart &chart)
{
  std::size_t n = 0;
  in >> n;
  LandArea l;
  l.boundary = readSegments(in, n);
  chart.land.push_back(l);
}

void readWallBlock(std::ifstream &in, SparseChart &chart)
{
  Wall w;
  std::size_t n = 0;
  in >> n;
  for (std::size_t k = 0; k < n; ++k)
  {
    Point p;
    in >> p.x >> p.y;
    w.line.push_back(p);
  }
  chart.walls.push_back(w);
}

void readBlock(const std::string &kw, std::ifstream &in, SparseChart &chart)
{
  if (kw == "META")
  {
    in >> chart.scale >> chart.originX >> chart.originY;
  }
  else if (kw == "CONTOUR")
  {
    readContourBlock(in, chart);
  }
  else if (kw == "SOUNDING")
  {
    readSoundingBlock(in, chart);
  }
  else if (kw == "DEPARE")
  {
    readDepareBlock(in, chart);
  }
  else if (kw == "WALL")
  {
    readWallBlock(in, chart);
  }
  else if (kw == "LAND")
  {
    readLandBlock(in, chart);
  }
}

void writeWalls(std::ofstream &out, const std::vector<Wall> &walls)
{
  for (const Wall &w : walls)
  {
    out << "WALL " << w.line.size() << '\n';
    for (const Point &p : w.line)
    {
      out << p.x << ' ' << p.y << '\n';
    }
  }
}

} // namespace

void writeChart(const SparseChart &chart, const std::string &path)
{
  std::ofstream out(path);
  out << std::setprecision(17);
  out << "# leadline sparse chart v1\n";
  out << "META " << chart.scale << ' ' << chart.originX << ' ' << chart.originY << '\n';
  for (const Contour &c : chart.contours)
  {
    out << "CONTOUR " << c.level << ' ' << c.segments.size() << '\n';
    writeSegments(out, c.segments);
  }
  out << "SOUNDING " << chart.soundings.size() << '\n';
  for (const Sounding &s : chart.soundings)
  {
    out << s.pos.x << ' ' << s.pos.y << ' ' << s.depth << '\n';
  }
  for (const DeparePolygon &d : chart.depare)
  {
    out << "DEPARE " << d.zmin << ' ' << d.zmax << ' ' << d.boundary.size() << '\n';
    writeSegments(out, d.boundary);
  }
  writeWalls(out, chart.walls);
  for (const LandArea &l : chart.land)
  {
    out << "LAND " << l.boundary.size() << '\n';
    writeSegments(out, l.boundary);
  }
}

SparseChart readChart(const std::string &path)
{
  std::ifstream in(path);
  std::string header;
  std::getline(in, header);
  SparseChart chart;
  std::string kw;
  while (in >> kw)
  {
    readBlock(kw, in, chart);
  }
  return chart;
}

} // namespace leadline
