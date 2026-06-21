#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "export/viewer_json.h"
#include "export/vtk_export.h"
#include "geomorph/confidence.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/sample.h"
#include "point.h"
#include "quantizer.h"
#include "seabed.h"
#include "stage4.h"
#include "tin_field.h"
#include "truth_field.h"
#include "validate/error_metrics.h"

namespace
{

constexpr const char *kVersion = "leadline 0.0.0 (scaffold)";

void printHelp()
{
  std::printf("%s\n", kVersion);
  std::printf("usage:\n");
  std::printf("  leadline --version\n");
  std::printf("  leadline gen-seabed <out.grid>          generate the analytic truth seabed\n");
  std::printf("  leadline stage1 <outdir>                analytic Stage 1: truth.grid + sparse.chart\n");
  std::printf("  leadline stage1-grid <in.grid> <out>    Stage 1 on a real DTM grid -> out chart\n");
  std::printf("  leadline triangulate <chart> <out.tin>  Delaunay TIN over chart soundings\n");
  std::printf("  leadline cdt <chart> <out.tin>          constrained Delaunay TIN (contours+walls)\n");
  std::printf("  leadline densify <chart> <out.iso> [m]   naive dense isobaths over the TIN (Stage 3)\n");
  std::printf("  leadline stage4 <outdir>                naive/geomorph/confidence grids + RMSE (Stage 4)\n");
  std::printf("  leadline vtk-export <outdir>            ParaView .vtk bundle (surface/edges/truth/sparse)\n");
  std::printf("  leadline viewer-export <outdir>         three.js viewer_data.js + section golden\n");
}

// Текстовый TIN: вершины с глубиной + треугольники + constrained-рёбра (wall=0/1). Глубина и
// флаги нужны рендеру гейта; геометрия — целые (точно), глубина — render-only.
void writeTin(const std::string &path, const leadline::Triangulation &tin, const std::vector<double> &depth,
              const std::vector<leadline::ConstraintSegment> &constrained, const leadline::SparseChart &chart)
{
  std::ofstream out(path);
  out << "TIN " << chart.scale << ' ' << chart.originX << ' ' << chart.originY << '\n';
  out << "V " << tin.vertices.size() << '\n';
  for (std::size_t i = 0; i < tin.vertices.size(); ++i)
  {
    out << tin.vertices[i].x << ' ' << tin.vertices[i].y << ' ' << depth[i] << '\n';
  }
  out << "T " << tin.triangles.size() << '\n';
  for (const leadline::Triangle &t : tin.triangles)
  {
    out << t.a << ' ' << t.b << ' ' << t.c << '\n';
  }
  out << "E " << constrained.size() << '\n';
  for (const leadline::ConstraintSegment &c : constrained)
  {
    out << c.u << ' ' << c.v << ' ' << (c.wall ? 1 : 0) << '\n';
  }
}

int cmdTriangulate(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "triangulate: usage: triangulate <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  std::vector<leadline::Point> nodes;
  std::vector<double> depth;
  for (const leadline::Sounding &s : chart.soundings)
  {
    nodes.push_back(s.pos);
    depth.push_back(s.depth);
  }
  const leadline::Triangulation tin = leadline::delaunay(nodes);
  writeTin(argv[3], tin, depth, {}, chart);
  std::printf("triangulate: %zu nodes -> %zu triangles, wrote %s\n", tin.vertices.size(), tin.triangles.size(),
              argv[3]);
  return 0;
}

int cmdCdt(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "cdt: usage: cdt <chart> <out.tin>\n");
    return 2;
  }
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  const leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  try
  {
    const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
    writeTin(argv[3], ct.mesh, in.depth, ct.constrained, chart);
    std::printf("cdt: %zu nodes, %zu constraints -> %zu triangles, %zu constrained edges, wrote %s\n", in.nodes.size(),
                in.constraints.size(), ct.mesh.triangles.size(), ct.constrained.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "cdt: %s\n", e.what());
    return 3;
  }
  return 0;
}

// Тонкие уровни СТРОГО между соседними источник-уровнями чарта (шаг interval). Densify не
// переэмитит сами источник-уровни -> чистый контраст до/после.
std::vector<double> densifiedLevels(const leadline::SparseChart &chart, double interval)
{
  std::vector<double> src;
  for (const leadline::Contour &c : chart.contours)
  {
    src.push_back(c.level);
  }
  std::sort(src.begin(), src.end());
  src.erase(std::unique(src.begin(), src.end()), src.end());
  std::vector<double> out;
  for (std::size_t i = 0; i + 1 < src.size(); ++i)
  {
    for (int k = 1; src[i] + k * interval < src[i + 1] - 1e-9; ++k)
    {
      out.push_back(src[i] + k * interval);
    }
  }
  return out;
}

void writeIso(const std::string &path, const std::vector<leadline::IsoLevel> &isos, const leadline::SparseChart &chart)
{
  std::ofstream out(path);
  if (!out)
  {
    throw std::runtime_error("cannot open output " + path);
  }
  out << std::setprecision(17);
  out << "ISO " << chart.scale << ' ' << chart.originX << ' ' << chart.originY << '\n';
  for (const leadline::IsoLevel &lv : isos)
  {
    out << "L " << lv.level << ' ' << lv.segs.size() << '\n';
    for (const leadline::IsoSeg &s : lv.segs)
    {
      out << s.ax << ' ' << s.ay << ' ' << s.bx << ' ' << s.by << '\n';
    }
  }
}

// Полный путь Стадии 3: чарт -> CDT -> честная глубина стен -> TIN -> плотные изобаты.
std::vector<leadline::IsoLevel> densifyChart(const leadline::SparseChart &chart, double interval)
{
  leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
  leadline::resolveWallNodeDepth(leadline::buildDcel(ct), in);
  const leadline::TinField tin = leadline::buildTinField(ct, in.depth);
  return leadline::contourLevels(tin, densifiedLevels(chart, interval));
}

int cmdDensify(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "densify: usage: densify <chart> <out.iso> [interval]\n");
    return 2;
  }
  const double interval = (argc > 4) ? std::atof(argv[4]) : 1.0;
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  try
  {
    const std::vector<leadline::IsoLevel> isos = densifyChart(chart, interval);
    std::size_t segs = 0;
    for (const leadline::IsoLevel &lv : isos)
    {
      segs += lv.segs.size();
    }
    writeIso(argv[3], isos, chart);
    std::printf("densify: %zu levels (step %.3g) -> %zu isobath segments, wrote %s\n", isos.size(), interval, segs,
                argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "densify: %s\n", e.what());
    return 3;
  }
  return 0;
}

using leadline::buildStage4Mesh;
using leadline::Stage4Mesh;

// Сэмплировать наив (P1), геоморф (aniso) и confidence в каждый узел правды (поля той же сетки).
void sampleStage4Fields(const Stage4Mesh &m, const leadline::TruthField &truth, leadline::TruthField &naive,
                        leadline::TruthField &geo, leadline::TruthField &conf)
{
  const double dRef = leadline::referenceScale(m.tin);
  const leadline::WallField wf = leadline::buildWallField(m.dcel, m.tin);
  int hint = 0;
  for (int j = 0; j < truth.ny(); ++j)
  {
    for (int i = 0; i < truth.nx(); ++i)
    {
      const leadline::Point q = m.quant.toGrid(truth.worldX(i), truth.worldY(j));
      const int f = leadline::locateFace(m.dcel, q, hint);
      if (f < 0)
      {
        naive.set(i, j, truth.at(i, j));
        geo.set(i, j, truth.at(i, j));
        conf.set(i, j, 0.0);
        continue;
      }
      hint = f;
      naive.set(i, j, leadline::baryDepth(m.tin, f, q));
      geo.set(i, j, leadline::geomorphDepthAt(m, wf, f, q));
      conf.set(i, j, leadline::confidenceAt(m.tin, f, q, dRef));
    }
  }
}

const char *regionTag(leadline::Region r)
{
  switch (r)
  {
  case leadline::Region::Channel:
    return "channel";
  case leadline::Region::Bank:
    return "bank";
  case leadline::Region::Slope:
    return "slope";
  default:
    return "wall";
  }
}

void writeStage4Metrics(const std::string &path, const std::vector<leadline::RegionReport> &reps)
{
  std::ofstream out(path);
  out << std::setprecision(6);
  out << "# region n rmse_naive rmse_geomorph reduction_pct\n";
  for (const leadline::RegionReport &r : reps)
  {
    out << regionTag(r.region) << ' ' << r.naive.n << ' ' << r.naive.rmse << ' ' << r.geomorph.rmse << ' '
        << r.reductionPct << '\n';
  }
}

// Display/экспортная поверхность = Clough-Tocher (продуктовый выбор: C1 + МНК-градиенты + натяжение
// против звона, см. DECISIONS 2026-06-21). Дефолт meш'а (MlsC0) оставлен для само-теста 057.
Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth)
{
  Stage4Mesh m = buildStage4Mesh(truth);
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  m.af = leadline::buildAnisoField(m.tin, m.dcel, p);
  return m;
}

void runStage4(const std::string &out, const leadline::GridSpec &spec, const leadline::TruthField &truth)
{
  const Stage4Mesh m = buildDisplayMesh(truth);
  leadline::TruthField naive(spec);
  leadline::TruthField geo(spec);
  leadline::TruthField conf(spec);
  sampleStage4Fields(m, truth, naive, geo, conf);
  truth.writeText(out + "/truth.grid");
  naive.writeText(out + "/naive.grid");
  geo.writeText(out + "/geomorph.grid");
  conf.writeText(out + "/confidence.grid");
  const leadline::SeabedParams params{};
  const leadline::ValidationInput vi{m.tin, m.dcel, m.af, truth, m.quant, params};
  writeStage4Metrics(out + "/metrics.txt", leadline::regionReports(vi));
}

int cmdStage4(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage4: usage: stage4 <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    runStage4(argv[2], spec, truth);
    std::printf("stage4: wrote truth/naive/geomorph/confidence grids + metrics.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "stage4: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdVtkExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "vtk-export: usage: vtk-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    const Stage4Mesh mesh = buildDisplayMesh(truth);
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, 4, 2);
    leadline::writeVtkBundle(data, argv[2]);
    std::printf("vtk-export: wrote tin_surface/tin_edges/truth/sparse .vtk to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "vtk-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdViewerExport(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "viewer-export: usage: viewer-export <outdir>\n");
    return 2;
  }
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(leadline::SeabedParams{}, spec);
  try
  {
    const Stage4Mesh mesh = buildDisplayMesh(truth);
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, 4, 3);
    leadline::writeViewerJs(data, std::string(argv[2]) + "/viewer_data.js");
    leadline::writeSectionGolden(mesh, data, {11.0, 12.0, 13.0, 14.0}, std::string(argv[2]) + "/section_golden.txt");
    std::printf("viewer-export: wrote viewer_data.js + section_golden.txt to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

int cmdGenSeabed(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "gen-seabed: missing <out.grid>\n");
    return 2;
  }
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(argv[2]);
  std::printf("wrote truth field %dx%d to %s\n", truth.nx(), truth.ny(), argv[2]);
  return 0;
}

int cmdStage1(int argc, char **argv)
{
  if (argc < 3)
  {
    std::fprintf(stderr, "stage1: missing <outdir>\n");
    return 2;
  }
  const std::string outdir = argv[2];
  const leadline::SeabedParams params;
  const leadline::GridSpec spec{201, 201, 0.0, 0.0, 5.0, 5.0};
  const leadline::TruthField truth = leadline::sampleSeabed(params, spec);
  truth.writeText(outdir + "/truth.grid");

  const leadline::Quantizer quant(1000.0, 0.0, 0.0); // мм-сетка над доменом 0..1000 м
  leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, leadline::ChartBuildOptions{});
  chart.walls.push_back(leadline::buildWall(params, quant)); // аналитическая стена
  leadline::writeChart(chart, outdir + "/sparse.chart");

  std::printf("stage1: wrote %s/truth.grid and %s/sparse.chart\n", outdir.c_str(), outdir.c_str());
  return 0;
}

// Подобрать «круглые» уровни изобат и DEPARE-полосу по диапазону глубин реального поля.
leadline::ChartBuildOptions deriveOptions(const leadline::TruthField &field)
{
  double mn = field.at(0, 0);
  double mx = field.at(0, 0);
  for (int j = 0; j < field.ny(); ++j)
  {
    for (int i = 0; i < field.nx(); ++i)
    {
      mn = std::min(mn, field.at(i, j));
      mx = std::max(mx, field.at(i, j));
    }
  }
  const double range = mx - mn;
  const double interval = (range > 150.0) ? 50.0 : (range > 60.0) ? 20.0 : 10.0;

  leadline::ChartBuildOptions opts;
  opts.levels.clear();
  for (double level = std::ceil(mn / interval) * interval; level < mx; level += interval)
  {
    opts.levels.push_back(level);
  }
  opts.soundingStep = std::max(1, std::min(field.nx(), field.ny()) / 14);
  if (opts.levels.size() >= 3)
  {
    opts.depareZmin = opts.levels[1];
    opts.depareZmax = opts.levels[opts.levels.size() - 2];
  }
  return opts;
}

int cmdStage1Grid(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "stage1-grid: usage: stage1-grid <in.grid> <out.chart>\n");
    return 2;
  }
  const leadline::TruthField truth = leadline::TruthField::readText(argv[2]);
  const leadline::Quantizer quant(100.0, 0.0, 0.0); // см-сетка
  const leadline::ChartBuildOptions opts = deriveOptions(truth);
  const leadline::SparseChart chart = leadline::buildSparseChart(truth, quant, opts);
  leadline::writeChart(chart, argv[3]);
  std::printf("stage1-grid: wrote %s (%zu isobath levels)\n", argv[3], opts.levels.size());
  return 0;
}

struct Command
{
  const char *name;
  int (*fn)(int, char **);
};

const std::array<Command, 9> kCommands = {{
    {"gen-seabed", cmdGenSeabed},
    {"stage1", cmdStage1},
    {"stage1-grid", cmdStage1Grid},
    {"triangulate", cmdTriangulate},
    {"cdt", cmdCdt},
    {"densify", cmdDensify},
    {"stage4", cmdStage4},
    {"vtk-export", cmdVtkExport},
    {"viewer-export", cmdViewerExport},
}};

} // namespace

int main(int argc, char **argv)
{
  const std::string cmd = (argc > 1) ? argv[1] : "";

  if (cmd == "--version")
  {
    std::printf("%s\n", kVersion);
    return 0;
  }
  if (cmd == "--help" || cmd.empty())
  {
    printHelp();
    return 0;
  }
  for (const Command &c : kCommands)
  {
    if (cmd == c.name)
    {
      return c.fn(argc, argv);
    }
  }

  std::fprintf(stderr, "unknown argument: %s\n", cmd.c_str());
  return 2;
}
