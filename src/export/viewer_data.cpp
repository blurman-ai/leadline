#include "export/viewer_data.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

#include "dcel.h"
#include "geomorph/bank_pit.h"
#include "geomorph/confidence.h"
#include "geomorph/slope.h"
#include "geomorph/wall_zdouble.h"
#include "interpolate/sample.h"

namespace leadline
{

namespace
{

constexpr double kPi = 3.14159265358979323846;
constexpr double kUpscaleEps = 0.01; // порог «апскейл сдвинул точку относительно наива» (метры)

struct RefineCtx
{
  const Stage4Mesh &mesh;
  const WallField &wf;
  double dRef;
  int k;
  const std::vector<int> &liftOf;     // base-face -> индекс pit-лифта (тальвег), -1 если нет
  const std::vector<BankLift> &lifts; // deep-якоря (только !isBank — дно канала)
  Probe &probe;                       // отладочный sink (085); NullProbe по умолчанию -> no-op
  bool emitDebug; // рисовать вставленные точки (только для базовой поверхности)
};

ViewerPt nodeWorld(const Quantizer &q, const Point &p) { return {q.toWorldX(p.x), q.toWorldY(p.y)}; }

// Одна вершина решётки грани f с барицентрикой (l0,l1,l2): мировая позиция + сэмпл обеих
// поверхностей и confidence в соответствующей точке сетки.
ViewerVertex latticeVertex(const RefineCtx &c, int f, const std::array<ViewerPt, 3> &corner,
                           const std::array<double, 3> &l)
{
  const double wx = l[0] * corner[0][0] + l[1] * corner[1][0] + l[2] * corner[2][0];
  const double wy = l[0] * corner[0][1] + l[1] * corner[1][1] + l[2] * corner[2][1];
  const Point q = c.mesh.quant.toGrid(wx, wy);
  const double zn = baryDepth(c.mesh.tin, f, q);
  const double zg = geomorphDepthAt(c.mesh, c.wf, f, q);
  // Слой тальвега: наив + прогиб к deep-якорю (реюз bankDomeAt — он P1-наив-базовый). Наив не трогаем.
  const int li = c.liftOf[static_cast<std::size_t>(f)];
  const double zt = li >= 0 ? bankDomeAt(c.mesh.tin, c.lifts[static_cast<std::size_t>(li)], q) : zn;
  return ViewerVertex{wx, wy, zn, zg, zt, confidenceAt(c.mesh.tin, f, q, c.dRef)};
}

// Суб-треугольники барицентрической решётки размера k по узлам id[(i,j)].
void emitSubTris(int k, const std::vector<int> &id, ViewerData &data)
{
  const auto at = [&](int a, int b) { return id[static_cast<std::size_t>(a * (k + 1) + b)]; };
  for (int i = 0; i < k; ++i)
  {
    for (int j = 0; j < k - i; ++j)
    {
      data.tris.push_back({at(i, j), at(i + 1, j), at(i, j + 1)});
      if (i + j < k - 1)
      {
        data.tris.push_back({at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)});
      }
    }
  }
}

// Наклон (мировой угол) и compass-экспозиция базовой грани f, продублированные на каждый её
// под-треугольник [fromTri, end). faceSlope даёт градиент в grid-единицах — домножаем на scale
// (сетки-на-метр) для мирового угла, иначе slope ≈0 везде; aspect масштаб-инвариантен.
void emitFaceSlope(const RefineCtx &c, int f, std::size_t fromTri, ViewerData &data)
{
  const FaceSlope fs = faceSlope(c.mesh.tin, f);
  const double worldGrad = std::sqrt(fs.dzdx * fs.dzdx + fs.dzdy * fs.dzdy) * c.mesh.quant.scale();
  const double slopeDeg = std::atan(worldGrad) * 180.0 / kPi;
  for (std::size_t s = fromTri; s < data.tris.size(); ++s)
  {
    data.triSlopeDeg.push_back(slopeDeg);
    data.triAspectDeg.push_back(fs.aspect);
  }
}

// Под-точки рефайна, где z отклонился от наив-P1 (для отладки): отдельно сглаживание и тальвег.
struct RefinePts
{
  std::vector<Vec3> smooth;
  std::vector<Vec3> thalweg;
};

// Заполнить решётку k×k под-вершин грани f в data.surface; id[] — их индексы (для сшивки треугольников).
// Вернуть строго-внутренние под-точки, где апскейл сдвинул z (на контурах/в плоскости z==наив — не вставил).
RefinePts buildLattice(const RefineCtx &c, int f, const std::array<ViewerPt, 3> &corner, std::vector<int> &id,
                       ViewerData &data)
{
  RefinePts pts;
  const int k = c.k;
  for (int i = 0; i <= k; ++i)
  {
    for (int j = 0; j <= k - i; ++j)
    {
      id[static_cast<std::size_t>(i * (k + 1) + j)] = static_cast<int>(data.surface.size());
      const double l1 = static_cast<double>(i) / k;
      const double l2 = static_cast<double>(j) / k;
      const ViewerVertex v = latticeVertex(c, f, corner, {1.0 - l1 - l2, l1, l2});
      if (i > 0 && j > 0 && i + j < k) // строго внутренние узлы (углы/рёбра = наив-узлы/контуры)
      {
        if (std::abs(v.zGeo - v.zNaive) > kUpscaleEps)
        {
          pts.smooth.push_back({v.x, v.y, v.zGeo});
        }
        if (std::abs(v.zThal - v.zNaive) > kUpscaleEps)
        {
          pts.thalweg.push_back({v.x, v.y, v.zThal});
        }
      }
      data.surface.push_back(v);
    }
  }
  return pts;
}

void emitRefineDebug(const RefineCtx &c, const RefinePts &pts)
{
  if (!c.emitDebug)
  {
    return;
  }
  if (!pts.smooth.empty())
  {
    c.probe.addPoints(pts.smooth, Attr{"апскейл/точки сглаживания", "#ffd24a", 3, ""});
  }
  if (!pts.thalweg.empty())
  {
    c.probe.addPoints(pts.thalweg, Attr{"апскейл/точки тальвега", "#3ad0ff", 3, ""});
  }
}

// Разбить грань f на k×k под-треугольников; вершины/треугольники дописываются в data.
void appendFace(const RefineCtx &c, int f, ViewerData &data)
{
  const Triangle &t = c.mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(f)];
  const std::vector<Point> &v = c.mesh.tin.ct.mesh.vertices;
  const std::array<ViewerPt, 3> corner = {nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.a)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.b)]),
                                          nodeWorld(c.mesh.quant, v[static_cast<std::size_t>(t.c)])};
  std::vector<int> id(static_cast<std::size_t>((c.k + 1) * (c.k + 1)), -1);
  const RefinePts pts = buildLattice(c, f, corner, id, data);
  emitRefineDebug(c, pts);
  const std::size_t before = data.tris.size();
  emitSubTris(c.k, id, data);
  emitFaceSlope(c, f, before, data);
}

void collectEdges(const Stage4Mesh &mesh, ViewerData &data)
{
  const std::vector<Point> &verts = mesh.tin.ct.mesh.vertices;
  for (std::size_t i = 0; i < verts.size(); ++i)
  {
    data.tinNodes.push_back(nodeWorld(mesh.quant, verts[i]));
    data.tinNodeZ.push_back(mesh.tin.depth[i]);
  }
  const std::vector<HalfEdge> &he = mesh.dcel.halfEdges;
  for (int h = 0; h < static_cast<int>(he.size()); ++h)
  {
    const int o = he[static_cast<std::size_t>(h)].origin;
    const int d = halfEdgeDest(mesh.dcel, h);
    if (he[static_cast<std::size_t>(h)].twin != -1 && o > d)
    {
      continue; // внутреннее ребро эмитим один раз (по меньшему origin)
    }
    const HalfEdge &e = he[static_cast<std::size_t>(h)];
    data.edges.push_back({o, d, e.wall ? 2 : (e.constrained ? 1 : 0)});
  }
}

void collectSparse(const Stage4Mesh &mesh, ViewerData &data)
{
  const Quantizer &q = mesh.quant;
  for (const Contour &c : mesh.chart.contours)
  {
    for (const Segment &s : c.segments)
    {
      data.contours.push_back({q.toWorldX(s.a.x), q.toWorldY(s.a.y), q.toWorldX(s.b.x), q.toWorldY(s.b.y), c.level});
    }
  }
  for (const Sounding &s : mesh.chart.soundings)
  {
    data.soundings.push_back({q.toWorldX(s.pos.x), q.toWorldY(s.pos.y), s.depth});
  }
  for (const Wall &w : mesh.chart.walls)
  {
    std::vector<ViewerPt> line;
    for (const Point &p : w.line)
    {
      line.push_back(nodeWorld(q, p));
    }
    data.walls.push_back(std::move(line));
  }
}

void collectTruth(const TruthField &truth, int stride, ViewerData &data)
{
  GridSpec s = truth.spec();
  GridSpec out{0, 0, s.x0, s.y0, s.dx * stride, s.dy * stride};
  for (int j = 0; j < truth.ny(); j += stride)
  {
    out.ny += 1;
    int cols = 0;
    for (int i = 0; i < truth.nx(); i += stride)
    {
      data.truthZ.push_back(truth.at(i, j));
      cols += 1;
    }
    out.nx = cols;
  }
  data.truthSpec = out;
}

// Через probe-канал (085): ориентир на самое глубокое место. TIN-вайрфрейм НЕ дублируем — рёбра
// базового CDT уже идут слоями TIN/рёбра+constrained+стены-рёбра (emitChartEdges).
void emitGeomorphProbe(Probe &probe, const ViewerData &data)
{
  if (data.surface.empty())
  {
    return;
  }
  std::size_t deep = 0;
  for (std::size_t i = 1; i < data.surface.size(); ++i)
  {
    deep = data.surface[i].zGeo > data.surface[deep].zGeo ? i : deep;
  }
  const ViewerVertex &v = data.surface[deep];
  const double span = std::max(data.bbox[1] - data.bbox[0], data.bbox[3] - data.bbox[2]);
  probe.landmark("самое глубокое", Vec3{v.x, v.y, v.zGeo}, span * 0.15);
}

// Одна именованная поверхность как отдельный слой (085: код добавляет именованные сущности).
// which: 0=наив, 1=геоморф, 2=тальвег.
void emitOneSurface(Probe &probe, const ViewerData &d, const std::string &name, int which)
{
  Surface s;
  s.name = name;
  for (const ViewerVertex &v : d.surface)
  {
    s.verts.push_back({v.x, v.y});
    s.z.push_back(which == 0 ? v.zNaive : which == 2 ? v.zThal : v.zGeo);
  }
  s.tris = d.tris;
  probe.addSurface(std::move(s));
}

// Поверхности ЧЕРЕЗ probe: каждая — СВОЙ слой с УНИКАЛЬНЫМ именем (без дублей листьев меню).
// full=false (DDT) -> только геоморф-вариант, помеченный "(DDT)".
void emitProbeSurfaces(Probe &probe, const ViewerData &d, bool full)
{
  if (!full)
  {
    emitOneSurface(probe, d, "поверхность/геоморф (DDT)", 1);
    return;
  }
  emitOneSurface(probe, d, "поверхность/геоморф", 1);
  emitOneSurface(probe, d, "поверхность/наив", 0);
  emitOneSurface(probe, d, "поверхность/тальвег", 2);
}

// Карта-источник ЧЕРЕЗ probe: контуры/соундинги/стены (стадия ingest). Стены — на средней глубине.
void emitChartSparse(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("ingest");
  std::vector<Vec3> cs;
  for (const ViewerSeg &c : d.contours)
  {
    cs.push_back({c.ax, c.ay, c.level});
    cs.push_back({c.bx, c.by, c.level});
  }
  probe.addSegments(cs, Attr{"карта/контуры", "#5fd0c0", 0, ""});
  std::vector<Vec3> snd;
  for (const ViewerSounding &v : d.soundings)
  {
    snd.push_back({v.x, v.y, v.depth});
  }
  probe.addPoints(snd, Attr{"карта/соундинги", "#dfe6ee", 2, ""});
  const double midZ = (d.bbox[4] + d.bbox[5]) / 2.0;
  for (const std::vector<ViewerPt> &w : d.walls)
  {
    std::vector<Vec3> wp;
    for (const ViewerPt &p : w)
    {
      wp.push_back({p[0], p[1], midZ});
    }
    probe.addPolyline(wp, Attr{"карта/стены", "#e2483d", 0, ""});
  }
}

// Рёбра базового CDT ЧЕРЕЗ probe, по типу = свой слой (стадия cdt). type 0=normal/1=constrained/2=wall.
void emitChartEdges(Probe &probe, const ViewerData &d)
{
  const StageScope s = probe.stage("cdt");
  const char *names[3] = {"TIN/рёбра", "TIN/constrained", "TIN/стены-рёбра"};
  const char *colors[3] = {"#7f8a99", "#e8a33d", "#e2483d"};
  for (int type = 0; type < 3; ++type)
  {
    std::vector<Vec3> seg;
    for (const ViewerEdge &e : d.edges)
    {
      if (e.type != type)
      {
        continue;
      }
      const ViewerPt &a = d.tinNodes[static_cast<std::size_t>(e.a)];
      const ViewerPt &b = d.tinNodes[static_cast<std::size_t>(e.b)];
      seg.push_back({a[0], a[1], d.tinNodeZ[static_cast<std::size_t>(e.a)]});
      seg.push_back({b[0], b[1], d.tinNodeZ[static_cast<std::size_t>(e.b)]});
    }
    probe.addSegments(seg, Attr{names[type], colors[type], 0, ""});
  }
}

// Held-out truth ЧЕРЕЗ probe как вайрфрейм-сетка (без стадии — это эталон-референс, не стадия пайплайна).
void emitTruthGrid(Probe &probe, const ViewerData &d)
{
  const GridSpec &g = d.truthSpec;
  std::vector<Vec3> seg;
  const auto at = [&](int i, int j)
  {
    const double z = d.truthZ[static_cast<std::size_t>(j * g.nx + i)];
    return Vec3{g.x0 + i * g.dx, g.y0 + j * g.dy, z};
  };
  for (int j = 0; j < g.ny; ++j)
  {
    for (int i = 0; i + 1 < g.nx; ++i)
    {
      seg.push_back(at(i, j));
      seg.push_back(at(i + 1, j));
    }
  }
  for (int j = 0; j + 1 < g.ny; ++j)
  {
    for (int i = 0; i < g.nx; ++i)
    {
      seg.push_back(at(i, j));
      seg.push_back(at(i, j + 1));
    }
  }
  probe.addSegments(seg, Attr{"truth/сетка", "#4a90d9", 0, ""});
}

// Телепорт-ориентиры на каждый ТАЛЬВЕГ (дно русла = pit-lift, !isBank): выпадашка «Лети сюда» -> к месту.
// Точка = центроид грани-якоря, глубина = донная цель (target). Банки (isBank) не берём.
void emitThalwegLandmarks(Probe &probe, const Stage4Mesh &mesh, const std::vector<BankLift> &lifts,
                          const std::array<double, 6> &bbox)
{
  const double r = std::max(bbox[1] - bbox[0], bbox[3] - bbox[2]) * 0.12;
  const std::vector<Point> &v = mesh.tin.ct.mesh.vertices;
  int n = 0;
  for (const BankLift &l : lifts)
  {
    if (l.isBank)
    {
      continue;
    }
    const Triangle &t = mesh.tin.ct.mesh.triangles[static_cast<std::size_t>(l.face)];
    const ViewerPt a = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.a)]);
    const ViewerPt b = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.b)]);
    const ViewerPt c = nodeWorld(mesh.quant, v[static_cast<std::size_t>(t.c)]);
    const Vec3 at{(a[0] + b[0] + c[0]) / 3.0, (a[1] + b[1] + c[1]) / 3.0, l.target};
    probe.landmark("тальвег #" + std::to_string(++n), at, r);
  }
}

void computeBbox(ViewerData &data)
{
  std::array<double, 6> b = {1e300, -1e300, 1e300, -1e300, 1e300, -1e300};
  for (const ViewerVertex &v : data.surface)
  {
    b[0] = std::min(b[0], v.x);
    b[1] = std::max(b[1], v.x);
    b[2] = std::min(b[2], v.y);
    b[3] = std::max(b[3], v.y);
    b[4] = std::min({b[4], v.zNaive, v.zGeo, v.zThal});
    b[5] = std::max({b[5], v.zNaive, v.zGeo, v.zThal});
  }
  data.bbox = b;
}

// liftOf[face] = индекс ямы (дно канала) для слоя тальвега; банки исключены (отдельный слой позже).
std::vector<int> buildPitLiftOf(const std::vector<BankLift> &lifts, std::size_t nTris)
{
  std::vector<int> liftOf(nTris, -1);
  for (std::size_t i = 0; i < lifts.size(); ++i)
  {
    if (!lifts[i].isBank)
    {
      liftOf[static_cast<std::size_t>(lifts[i].face)] = static_cast<int>(i);
    }
  }
  return liftOf;
}

// Полная сцена помимо поверхности: вайрфрейм геоморфа + карта-источник + truth-сетка.
void emitFullScene(Probe &probe, ViewerData &data)
{
  {
    const StageScope geo = probe.stage("geomorph");
    emitGeomorphProbe(probe, data); // вайрфрейм + ориентир «самое глубокое»
  }
  emitChartSparse(probe, data);
  emitChartEdges(probe, data);
  emitTruthGrid(probe, data);
}

} // namespace

ViewerData buildViewerData(const Stage4Mesh &mesh, const TruthField &truth, ViewerOptions opts, Probe &probe)
{
  const WallField wf = buildWallField(mesh.dcel, mesh.tin);
  const std::vector<BankLift> lifts = detectBankLifts(mesh.tin, mesh.dcel, mesh.chart);
  const std::vector<int> liftOf = buildPitLiftOf(lifts, mesh.tin.ct.mesh.triangles.size());
  const RefineCtx ctx{mesh,          wf, referenceScale(mesh.tin), std::max(1, opts.refine), liftOf, lifts, probe,
                      opts.fullScene};
  ViewerData data;
  {
    const StageScope geo = probe.stage("geomorph"); // вставленные точки помечаются стадией-источником
    for (int f = 0; f < static_cast<int>(mesh.tin.ct.mesh.triangles.size()); ++f)
    {
      appendFace(ctx, f, data);
    }
  }
  collectEdges(mesh, data);
  collectSparse(mesh, data);
  collectTruth(truth, std::max(1, opts.truthStride), data);
  computeBbox(data);
  emitProbeSurfaces(probe, data, opts.fullScene); // каждая поверхность — свой слой
  if (opts.fullScene)
  {
    emitFullScene(probe, data);
    emitThalwegLandmarks(probe, mesh, lifts, data.bbox);
  }
  return data;
}

} // namespace leadline
