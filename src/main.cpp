#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>
#include <iomanip>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "cdt.h"
#include "cdt_input.h"
#include "chart.h"
#include "contour_tin.h"
#include "dcel.h"
#include "debug/insert_probe_sink.h"
#include "densify.h"
#include "export/gallery_export.h"
#include "export/probe_json.h"
#include "export/viewer_json.h"
#include "export/vtk_export.h"
#include "geomorph/confidence.h"
#include "geomorph/sliver.h"
#include "interpolate/aniso_estimator.h"
#include "interpolate/ddt.h"
#include "interpolate/refine.h"
#include "interpolate/sample.h"
#include "point.h"
#include "preprocess/contour_collapse.h"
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
  std::printf("  leadline densify <chart> <out.iso> [step] [maxDepth] [--uniform]  dense isobaths (Stage 3)\n");
  std::printf("  leadline stage4 <outdir>                naive/geomorph/confidence grids + RMSE (Stage 4)\n");
  std::printf("  leadline vtk-export <outdir>            ParaView .vtk bundle (surface/edges/truth/sparse)\n");
  std::printf("  leadline viewer-export <outdir>         three.js viewer_data.js + section golden\n");
  std::printf("  leadline gallery-export <outdir> <chart...>  per-chart gallery scenes + manifest (106)\n");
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

// Полный путь Стадии 3: чарт -> CDT -> честная глубина стен -> TIN -> density-adaptive изобаты
// с depth-cap. adaptive=false -> равномерный шаг по всем граням (baseline для контраста гейта).
std::vector<leadline::IsoLevel> densifyChart(const leadline::SparseChart &chart, const leadline::DensifyParams &p,
                                             bool adaptive)
{
  leadline::CdtInput in = leadline::cdtInputFromChart(chart);
  const leadline::ConstrainedTriangulation ct = leadline::delaunayConstrained(in.nodes, in.constraints);
  leadline::resolveWallNodeDepth(leadline::buildDcel(ct), in);
  const leadline::TinField tin = leadline::buildTinField(ct, in.depth);
  const std::vector<double> levels = leadline::densifiedLevels(chart, p);
  if (!adaptive)
  {
    return leadline::contourLevels(tin, levels);
  }
  return leadline::densifyAdaptive(tin, chart.scale, p, levels);
}

bool isFlag(const char *a) { return std::string(a) == "--uniform"; }

leadline::DensifyParams parseDensifyParams(int argc, char **argv)
{
  leadline::DensifyParams p;
  if (argc > 4 && !isFlag(argv[4]))
  {
    p.interval = std::atof(argv[4]);
  }
  if (argc > 5 && !isFlag(argv[5]))
  {
    p.maxDepth = std::atof(argv[5]);
  }
  return p;
}

int cmdDensify(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "densify: usage: densify <chart> <out.iso> [interval] [maxDepth] [--uniform]\n");
    return 2;
  }
  const leadline::DensifyParams p = parseDensifyParams(argc, argv);
  const bool adaptive = !isFlag(argv[argc - 1]);
  const leadline::SparseChart chart = leadline::readChart(argv[2]);
  try
  {
    const std::vector<leadline::IsoLevel> isos = densifyChart(chart, p, adaptive);
    std::size_t segs = 0;
    for (const leadline::IsoLevel &lv : isos)
    {
      segs += lv.segs.size();
    }
    writeIso(argv[3], isos, chart);
    std::printf("densify: %zu levels (step %.3g, cap %.3g, %s) -> %zu segments, wrote %s\n", isos.size(), p.interval,
                p.maxDepth, adaptive ? "adaptive" : "uniform", segs, argv[3]);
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
Stage4Mesh buildDisplayMesh(const leadline::TruthField &truth, double targetScaleDenom = 0.0)
{
  Stage4Mesh m = buildStage4Mesh(truth, targetScaleDenom); // контуры генерализуются в источнике -> в наив/CDT
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  m.af = leadline::buildAnisoField(m.tin, m.dcel, p);
  return m;
}

// DDT-вариант display-меша (084): развернуть диагонали вдоль фич (ABN-swap, дефолт mg=0.01),
// пересобрать DCEL и поверхность. Для тумблера baseline↔DDT во вьювере — видно, как меняются
// поверхность и синтетические изобаты на канале/у причала. unitsPerMeter = scale карты.
[[maybe_unused]] Stage4Mesh buildDdtMesh(const Stage4Mesh &base)
{
  leadline::DdtResult r = leadline::ddtSwap(base.tin, base.chart.scale);
  leadline::Dcel dcel = leadline::buildDcel(r.tin.ct);
  leadline::AnisoParams p;
  p.method = leadline::SurfaceMethod::CloughTocher;
  leadline::AnisoField af = leadline::buildAnisoField(r.tin, dcel, p);
  return Stage4Mesh{std::move(r.tin), std::move(dcel), std::move(af), base.quant, base.chart};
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
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, {4, 2});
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

// 040/085: прогнать реальные операторы-вставщики Steiner-точек через хук ProbeInsertSink — каждый
// рисует СВОИ вставленные точки своим слоем. Оператор про probe не знает (вся инструментация — в
// выборе sink, ноль копипаста). Сейчас одна фаза (refine, 040); carve/sliver добавляются так же —
// строкой создания sink + вызовом оператора, без правок операторов.
void upscalePhasesToProbe(const Stage4Mesh &mesh, leadline::SceneProbe &probe)
{
  const leadline::StageScope stage = probe.stage("geomorph");
  leadline::CdtInput in = leadline::cdtInputFromChart(mesh.chart);
  leadline::ProbeInsertSink sink(in, mesh.quant, probe, "апскейл/рефайн (Steiner)", "#ff8a3d");
  leadline::RefineParams rp;
  rp.greedyWorstFirst = true; // одна вставка -> перестройка -> следующая на новой поверхности (не кучкуются)
  rp.maxMeanEdge = 9000.0; // порог-остановка = эффективное мин-расстояние между вставками
  rp.maxIterations = 600; // верхний предел числа вставленных точек
  (void)leadline::refine(mesh.tin, rp, sink);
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
    // Прореживание контуров В ИСТОЧНИКЕ (генерализация 086) -> идёт в CDT/наив, не только в дисплей.
    // denom=6250 -> ε≈0.3мм×6250≈1.9 м (вчетверо мягче 25000: DP по перп-допуску съедал форму).
    const Stage4Mesh mesh = buildDisplayMesh(truth, 6250.0);
    leadline::SceneProbe probe;
    leadline::ViewerOptions opts;
    opts.truthStride = 3;
    // База (дем+контуры+наив) + ФАЗА АПСКЕЙЛА: геоморф/тальвег поверхности (тумблер наив↔геоморф) и
    // точки вставки (Steiner) отдельным слоем «апскейл/рефайн (Steiner)» — иначе во вьювере только наив.
    const leadline::ViewerData data = leadline::buildViewerData(mesh, truth, opts, probe);
    leadline::emitUpscaleScene(mesh, truth, probe);
    upscalePhasesToProbe(mesh, probe);
    leadline::writeSectionGolden(mesh, data, {11.0, 12.0, 13.0, 14.0}, std::string(argv[2]) + "/section_golden.txt");
    leadline::writeProbeJs(probe.scene(), std::string(argv[2]) + "/probe_scene.js");
    std::printf("viewer-export: wrote probe_scene.js (база+апскейл: геоморф/тальвег+Steiner) to %s\n", argv[2]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export: %s\n", e.what());
    return 3;
  }
  return 0;
}

// Экспорт вьювера из РЕАЛЬНОГО чарта (рецепт chart_audit). Truth-слой пуст (у реальной карты
// ground-truth нет — collectTruth с пустой сеткой ничего не пишет, bbox берётся из меша).
// Чарт -> Stage4Mesh (CDT + стены + анизотропия CloughTocher). Тот же ручной pipeline, что в chart_audit.
leadline::Stage4Mesh buildChartMesh(const leadline::SparseChart &chart)
{
  using namespace leadline;
  CdtInput in = cdtInputFromChart(chart);
  ConstrainedTriangulation ct = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(ct), in);
  TinField tin = buildTinField(ct, in.depth);
  Dcel dcel = buildDcel(tin.ct);
  AnisoParams ap;
  ap.method = SurfaceMethod::CloughTocher;
  AnisoField af = buildAnisoField(tin, dcel, ap);
  return Stage4Mesh{std::move(tin), std::move(dcel), std::move(af),
                    Quantizer(chart.scale, chart.originX, chart.originY), chart};
}

// gallery-export <outdir> <chart...> : по каждому чарту probe-сцена (источник+TIN+классификатор) +
// профиль-golden в outdir/gallery/, общий outdir/manifest.js. Пустые/несобравшиеся карты пропускаются.
int cmdGalleryExport(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "gallery-export: usage: gallery-export <outdir> <chart> [chart...]\n");
    return 2;
  }
  std::vector<std::string> charts;
  for (int i = 3; i < argc; ++i)
  {
    charts.emplace_back(argv[i]);
  }
  return leadline::exportGallery(charts, argv[2], 50) > 0 ? 0 : 3;
}

int cmdViewerExportChart(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "viewer-export-chart: usage: viewer-export-chart <chart> <outdir>\n");
    return 2;
  }
  using namespace leadline;
  try
  {
    const SparseChart chart = readChart(argv[2]);
    const Stage4Mesh mesh = buildChartMesh(chart);
    SceneProbe probe;
    // ШАГ 1: база (дем+контуры+наив). Фазу апскейла не вызываем.
    const ViewerData data = buildViewerData(mesh, TruthField{GridSpec{}}, {}, probe);
    writeSectionGolden(mesh, data, {5.0, 10.0, 15.0, 20.0}, std::string(argv[3]) + "/section_golden.txt");
    writeProbeJs(probe.scene(), std::string(argv[3]) + "/probe_scene.js");
    std::printf("viewer-export-chart: wrote probe_scene.js + section_golden.txt to %s\n", argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "viewer-export-chart: %s\n", e.what());
    return 3;
  }
  return 0;
}

// --- insert-demo: три слоя для вьювера (TIN до вставки / вставленные точки / TIN после) ---
std::array<double, 6> bboxOf(const std::vector<leadline::Point> &v, const std::vector<double> &depth,
                             const leadline::Quantizer &q)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    const double x = q.toWorldX(v[i].x);
    const double y = q.toWorldY(v[i].y);
    b[0] = std::min(b[0], x);
    b[1] = std::max(b[1], x);
    b[2] = std::min(b[2], y);
    b[3] = std::max(b[3], y);
    b[4] = std::min(b[4], depth[i]);
    b[5] = std::max(b[5], depth[i]);
  }
  return b;
}

// TIN как {nodes:[[x,y,z]], edges:[[i,j]]} (рёбра дедуплицированы). Чистая сериализация для вьювера.
void emitTinJson(std::ofstream &o, const char *key, const leadline::ConstrainedTriangulation &ct,
                 const std::vector<double> &depth, const leadline::Quantizer &q)
{
  o << '"' << key << "\":{\"nodes\":[";
  const std::vector<leadline::Point> &v = ct.mesh.vertices;
  for (std::size_t i = 0; i < v.size(); ++i)
  {
    o << (i ? "," : "") << '[' << q.toWorldX(v[i].x) << ',' << q.toWorldY(v[i].y) << ',' << depth[i] << ']';
  }
  o << "],\"edges\":[";
  std::set<std::pair<int, int>> seen;
  bool first = true;
  for (const leadline::Triangle &t : ct.mesh.triangles)
  {
    const std::array<std::array<int, 2>, 3> es = {{{t.a, t.b}, {t.b, t.c}, {t.c, t.a}}};
    for (const std::array<int, 2> &e : es)
    {
      const std::pair<int, int> k{std::min(e[0], e[1]), std::max(e[0], e[1])};
      if (seen.insert(k).second)
      {
        o << (first ? "" : ",") << '[' << k.first << ',' << k.second << ']';
        first = false;
      }
    }
  }
  o << "]}";
}

constexpr double kInsertSliverDeg = 10.0;

// Минимальный угол грани (градусы) через atan2(|cross|,dot) — для пометки оставшихся щепок.
double triMinAngleDeg(const leadline::Point &a, const leadline::Point &b, const leadline::Point &c)
{
  const auto ang = [](const leadline::Point &p, const leadline::Point &q, const leadline::Point &r)
  {
    const double ux = static_cast<double>(q.x - p.x), uy = static_cast<double>(q.y - p.y);
    const double vx = static_cast<double>(r.x - p.x), vy = static_cast<double>(r.y - p.y);
    return std::atan2(std::fabs(ux * vy - uy * vx), ux * vx + uy * vy) * 180.0 / 3.14159265358979323846;
  };
  return std::min({ang(a, b, c), ang(b, c, a), ang(c, a, b)});
}

constexpr double kFlatEps = 1e-3; // перепад глубины < этого = ПЛОСКАЯ грань (все вершины на одном уровне)

// Грани-щепки (min-угол < порога) как [a,b,c,kind]. kind: 0 = ПЛОСКАЯ (все 3 точки на одном уровне =
// честный invalid-flat, отдельный вопрос), 1 = с ПЕРЕПАДОМ (изобата→изобата / изобата→саундинг — мишень).
std::vector<std::array<int, 4>> collectSliverTris(const leadline::Triangulation &m, const std::vector<double> &depth)
{
  std::vector<std::array<int, 4>> out;
  for (const leadline::Triangle &t : m.triangles)
  {
    const std::size_t a = static_cast<std::size_t>(t.a), b = static_cast<std::size_t>(t.b);
    const std::size_t c = static_cast<std::size_t>(t.c);
    if (triMinAngleDeg(m.vertices[a], m.vertices[b], m.vertices[c]) >= kInsertSliverDeg)
    {
      continue;
    }
    const double span = std::max({depth[a], depth[b], depth[c]}) - std::min({depth[a], depth[b], depth[c]});
    out.push_back({t.a, t.b, t.c, span > kFlatEps ? 1 : 0});
  }
  return out;
}

// Число depth-spanning щепок (kind==1) в наборе collectSliverTris — для headline до/после.
std::size_t spanCount(const std::vector<std::array<int, 4>> &v)
{
  return static_cast<std::size_t>(
      std::count_if(v.begin(), v.end(), [](const std::array<int, 4> &t) { return t[3] == 1; }));
}

// Слои insert-demo: TIN до/после, augmented-вход, n0 исходных узлов, spanning-щепок ДО, оставшиеся щепки.
struct InsertDemo
{
  leadline::TinField before;
  leadline::TinField after;
  leadline::CdtInput aug;
  std::size_t n0;
  std::size_t spanBefore;
  std::vector<std::array<int, 4>> remaining; // [a,b,c,kind] kind 0=плоская,1=с перепадом
};

// Чарт → 079 схлопывание входных игл → CDT (before) → 077 кластер-рефайнмент (passes) → CDT (after).
InsertDemo buildInsertDemo(const leadline::SparseChart &chart, int passes)
{
  using namespace leadline;
  CdtInput in = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation beforeCT = delaunayConstrained(in.nodes, in.constraints);
  resolveWallNodeDepth(buildDcel(beforeCT), in);
  TinField before = buildTinField(beforeCT, in.depth);
  const std::size_t spanBefore = spanCount(collectSliverTris(before.ct.mesh, before.depth));
  const std::size_t n0 = in.nodes.size();
  CdtInput aug = refineSliverClustersIter(in, 10.0, 30.0, 0.05, passes);
  ConstrainedTriangulation afterCT = delaunayConstrained(aug.nodes, aug.constraints);
  resolveWallNodeDepth(buildDcel(afterCT), aug);
  TinField after = buildTinField(afterCT, aug.depth);
  std::vector<std::array<int, 4>> remaining = collectSliverTris(after.ct.mesh, after.depth);
  return InsertDemo{std::move(before), std::move(after), std::move(aug), n0, spanBefore, std::move(remaining)};
}

// Сериализует три слоя в insert_data.js: bbox, TIN до, вставленные узлы [n0..], TIN после.
void writeInsertJs(const std::string &dir, const InsertDemo &d, const leadline::Quantizer &q)
{
  const std::array<double, 6> bb = bboxOf(d.after.ct.mesh.vertices, d.after.depth, q);
  std::ofstream o(dir + "/insert_data.js");
  o << "window.INSERT_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "before", d.before.ct, d.before.depth, q);
  o << ",\"inserted\":[";
  for (std::size_t i = d.n0; i < d.aug.nodes.size(); ++i)
  {
    o << (i > d.n0 ? "," : "") << '[' << q.toWorldX(d.aug.nodes[i].x) << ',' << q.toWorldY(d.aug.nodes[i].y) << ','
      << d.aug.depth[i] << ']';
  }
  o << "],";
  emitTinJson(o, "after", d.after.ct, d.after.depth, q);
  o << ",\"remaining\":[";
  for (std::size_t i = 0; i < d.remaining.size(); ++i)
  {
    o << (i ? "," : "") << '[' << d.remaining[i][0] << ',' << d.remaining[i][1] << ',' << d.remaining[i][2] << ','
      << d.remaining[i][3] << ']';
  }
  o << "]}";
}

int cmdInsertDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "insert-demo: usage: insert-demo <chart> <outdir> [passes=12]\n");
    return 2;
  }
  try
  {
    const int passes = (argc > 4) ? std::atoi(argv[4]) : 12;
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scale, chart.originX, chart.originY);
    const InsertDemo d = buildInsertDemo(chart, passes);
    writeInsertJs(argv[3], d, q);
    std::printf("insert-demo: passes=%d nodes %zu→%zu spanning %zu→%zu (remaining %zu) -> %s\n", passes, d.n0,
                d.after.ct.mesh.vertices.size(), d.spanBefore, spanCount(d.remaining), d.remaining.size(), argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "insert-demo: %s\n", e.what());
    return 3;
  }
  return 0;
}

// Точки, вставленные на одном проходе [prevN..), как JSON [[x,y,z]].
void emitPassPts(std::ofstream &o, std::size_t prevN, const leadline::CdtInput &next, const leadline::Quantizer &q)
{
  o << '[';
  for (std::size_t i = prevN; i < next.nodes.size(); ++i)
  {
    o << (i > prevN ? "," : "") << '[' << q.toWorldX(next.nodes[i].x) << ',' << q.toWorldY(next.nodes[i].y) << ','
      << next.depth[i] << ']';
  }
  o << ']';
}

// 6 проходов кластер-рефайнмента; каждый проход → {pts:[вставленные], tin:{nodes,edges после вставки}}.
// TIN после прохода даёт подтверждение: видно, что точка села внутрь фэна и разбила его. Закрывает объект.
void emitStepPasses(std::ofstream &o, leadline::CdtInput cur, const leadline::Quantizer &q)
{
  using namespace leadline;
  o << ",\"passes\":[";
  for (int pass = 0; pass < 6; ++pass)
  {
    const ConstrainedTriangulation ct = delaunayConstrained(cur.nodes, cur.constraints);
    const CdtInput next = refineSliverClusters(cur, ct.mesh, 10.0, 30.0, 0.05);
    const ConstrainedTriangulation nct = delaunayConstrained(next.nodes, next.constraints);
    o << (pass ? ",{" : "{") << "\"pts\":";
    emitPassPts(o, cur.nodes.size(), next, q);
    o << ',';
    emitTinJson(o, "tin", nct, next.depth, q);
    o << '}';
    cur = next;
  }
  o << "]}";
}

// chart → collapse → base CDT → steps_data.js (bbox + base TIN + 6 проходов точек).
void writeStepsJs(const std::string &dir, const leadline::SparseChart &chart, const leadline::Quantizer &q)
{
  using namespace leadline;
  CdtInput cur = collapseContourNeedles(cdtInputFromChart(chart)).input;
  ConstrainedTriangulation baseCT = delaunayConstrained(cur.nodes, cur.constraints);
  resolveWallNodeDepth(buildDcel(baseCT), cur);
  const TinField base = buildTinField(baseCT, cur.depth);
  const std::array<double, 6> bb = bboxOf(base.ct.mesh.vertices, base.depth, q);
  std::ofstream o(dir + "/steps_data.js");
  o << "window.STEPS_DATA={\"bbox\":[";
  for (int i = 0; i < 6; ++i)
  {
    o << (i ? "," : "") << bb[static_cast<std::size_t>(i)];
  }
  o << "],";
  emitTinJson(o, "base", base.ct, base.depth, q);
  emitStepPasses(o, cur, q);
}

// steps-demo: исходный TIN + точки каждого из 6 проходов кластер-рефайнмента (слои в tools/viewer/steps.html).
int cmdStepsDemo(int argc, char **argv)
{
  if (argc < 4)
  {
    std::fprintf(stderr, "steps-demo: usage: steps-demo <chart> <outdir>\n");
    return 2;
  }
  try
  {
    const leadline::SparseChart chart = leadline::readChart(argv[2]);
    const leadline::Quantizer q(chart.scale, chart.originX, chart.originY);
    writeStepsJs(argv[3], chart, q);
    std::printf("steps-demo: 6 проходов -> %s\n", argv[3]);
  }
  catch (const std::exception &e)
  {
    std::fprintf(stderr, "steps-demo: %s\n", e.what());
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

const std::array<Command, 13> kCommands = {{
    {"gen-seabed", cmdGenSeabed},
    {"stage1", cmdStage1},
    {"stage1-grid", cmdStage1Grid},
    {"triangulate", cmdTriangulate},
    {"cdt", cmdCdt},
    {"densify", cmdDensify},
    {"stage4", cmdStage4},
    {"vtk-export", cmdVtkExport},
    {"viewer-export", cmdViewerExport},
    {"viewer-export-chart", cmdViewerExportChart},
    {"gallery-export", cmdGalleryExport},
    {"insert-demo", cmdInsertDemo},
    {"steps-demo", cmdStepsDemo},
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
